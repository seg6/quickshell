#include "backend.hpp"

#import <CoreLocation/CoreLocation.h>
#import <CoreWLAN/CoreWLAN.h>
#import <Foundation/Foundation.h>
#import <SystemConfiguration/SystemConfiguration.h>
#include <qhash.h>
#include <qlist.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qpointer.h>
#include <qstring.h>
#include <qtimer.h>

#include "../../core/logcat.hpp"
#include "../device.hpp"
#include "../enums.hpp"
#include "../network.hpp"
#include "../wifi.hpp"
#include "../wired.hpp"

namespace qs::network {

namespace {
QS_LOGGING_CATEGORY(logMacNetwork, "quickshell.network.macos", QtWarningMsg);

struct InterfaceInfo {
	QString name;
	QString address;
	bool wifi = false;
};

QList<InterfaceInfo> hardwareInterfaces() {
	auto result = QList<InterfaceInfo>();
	NSArray* interfaces = CFBridgingRelease(SCNetworkInterfaceCopyAll());

	for (id object in interfaces) {
		auto interface = (__bridge SCNetworkInterfaceRef) object;
		auto type = (__bridge NSString*) SCNetworkInterfaceGetInterfaceType(interface);
		auto* name = (__bridge NSString*) SCNetworkInterfaceGetBSDName(interface);
		if (name == nil) continue;

		auto wifi = [type isEqualToString:(__bridge NSString*) kSCNetworkInterfaceTypeIEEE80211];
		auto wired = [type isEqualToString:(__bridge NSString*) kSCNetworkInterfaceTypeEthernet];
		if (!wifi && !wired) continue;

		auto info = InterfaceInfo();
		info.name = QString::fromNSString(name);
		info.address = QString::fromNSString(
		    (__bridge NSString*) SCNetworkInterfaceGetHardwareAddressString(interface)
		);
		info.wifi = wifi;
		result.append(info);
	}

	return result;
}

NSDictionary* storeValue(SCDynamicStoreRef store, NSString* key) {
	return CFBridgingRelease(SCDynamicStoreCopyValue(store, (__bridge CFStringRef) key));
}

bool linkActive(SCDynamicStoreRef store, const QString& interface) {
	auto* key =
	    [NSString stringWithFormat:@"State:/Network/Interface/%@/Link", interface.toNSString()];
	return [storeValue(store, key)[@"Active"] boolValue];
}

bool hasAddress(SCDynamicStoreRef store, const QString& interface) {
	auto* name = interface.toNSString();
	auto* v4 = [NSString stringWithFormat:@"State:/Network/Interface/%@/IPv4", name];
	auto* v6 = [NSString stringWithFormat:@"State:/Network/Interface/%@/IPv6", name];
	if ([storeValue(store, v4)[@"Addresses"] count] != 0) return true;

	// Every active interface has a link-local IPv6 address, which says nothing.
	for (NSString* address in storeValue(store, v6)[@"Addresses"]) {
		if (![address hasPrefix:@"fe80"]) return true;
	}

	return false;
}

// Tunnel interfaces that carry IPv4, by name, with their address. macOS keeps a
// few tunnels of its own around that only ever have link-local IPv6 addresses,
// which is what tells them apart from a VPN that is up.
QHash<QString, QString> activeTunnels(SCDynamicStoreRef store) {
	auto tunnels = QHash<QString, QString>();

	NSArray* keys = CFBridgingRelease(SCDynamicStoreCopyKeyList(
	    store,
	    CFSTR("State:/Network/Interface/(utun|ipsec|ppp|tun|tap)[0-9]+/IPv4")
	));

	for (NSString* key in keys) {
		auto* parts = [key componentsSeparatedByString:@"/"];
		if ([parts count] < 4) continue;

		NSArray* addresses = storeValue(store, key)[@"Addresses"];
		if ([addresses count] == 0) continue;

		tunnels.insert(QString::fromNSString(parts[3]), QString::fromNSString(addresses[0]));
	}

	return tunnels;
}

NetworkConnectivity::Enum connectivity(SCDynamicStoreRef store) {
	// A primary service means the system has picked a route to the internet.
	auto* global = storeValue(store, @"State:/Network/Global/IPv4");
	if (global[@"PrimaryService"] != nil) return NetworkConnectivity::Full;

	global = storeValue(store, @"State:/Network/Global/IPv6");
	return global[@"PrimaryService"] != nil ? NetworkConnectivity::Full : NetworkConnectivity::None;
}

WifiSecurityType::Enum securityType(CWSecurity security) {
	switch (security) {
	case kCWSecurityNone: return WifiSecurityType::Open;
	case kCWSecurityWEP: return WifiSecurityType::StaticWep;
	case kCWSecurityDynamicWEP: return WifiSecurityType::DynamicWep;
	case kCWSecurityWPAPersonal:
	case kCWSecurityWPAPersonalMixed: return WifiSecurityType::WpaPsk;
	case kCWSecurityWPA2Personal:
	case kCWSecurityPersonal: return WifiSecurityType::Wpa2Psk;
	case kCWSecurityWPA3Personal:
	case kCWSecurityWPA3Transition: return WifiSecurityType::Sae;
	case kCWSecurityWPAEnterprise:
	case kCWSecurityWPAEnterpriseMixed: return WifiSecurityType::WpaEap;
	case kCWSecurityWPA2Enterprise:
	case kCWSecurityEnterprise:
	case kCWSecurityWPA3Enterprise: return WifiSecurityType::Wpa2Eap;
	case kCWSecurityOWE:
	case kCWSecurityOWETransition: return WifiSecurityType::Owe;
	default: return WifiSecurityType::Unknown;
	}
}

// RSSI in dBm to the 0 to 1 scale the frontend uses.
qreal signalStrength(NSInteger rssi) {
	if (rssi == 0) return 0;
	return std::clamp((static_cast<qreal>(rssi) + 100) / 50, 0.0, 1.0);
}

void onStoreChanged(SCDynamicStoreRef /*store*/, CFArrayRef /*keys*/, void* info) {
	static_cast<MacNetworkBackend*>(info)->refresh();
}

// Shown for the connected network when macOS withholds its name.
const QString UNNAMED = QStringLiteral("Wi-Fi"); // NOLINT

} // namespace

MacNetworkBackend::MacNetworkBackend(QObject* parent): NetworkBackend(parent) {
	this->scanTimer.setInterval(15000);
	QObject::connect(&this->scanTimer, &QTimer::timeout, this, [this] {
		for (auto it = this->devices.begin(); it != this->devices.end(); ++it) {
			auto* wifi = qobject_cast<WifiDevice*>(it.value());
			if (wifi != nullptr && wifi->scannerEnabled()) this->scan(it.key());
		}
	});
}

MacNetworkBackend::~MacNetworkBackend() {
	if (this->storeSource != nullptr) {
		auto source = static_cast<CFRunLoopSourceRef>(this->storeSource);
		CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
		CFRelease(source);
	}

	if (this->store != nullptr) CFRelease(static_cast<SCDynamicStoreRef>(this->store));
}

void MacNetworkBackend::start() {
	SCDynamicStoreContext context = {0, this, nullptr, nullptr, nullptr};
	auto store = SCDynamicStoreCreate(nullptr, CFSTR("quickshell"), &onStoreChanged, &context);
	this->store = const_cast<void*>(static_cast<const void*>(store));

	if (store != nullptr) {
		NSArray* patterns = @[
			@"State:/Network/Interface/.*/Link",
			@"State:/Network/Interface/.*/IPv4",
			@"State:/Network/Interface/.*/IPv6",
			@"State:/Network/Interface/.*/AirPort",
			@"State:/Network/Global/IPv4",
			@"State:/Network/Global/IPv6",
			@"State:/Network/Interface",
		];

		SCDynamicStoreSetNotificationKeys(store, nullptr, (__bridge CFArrayRef) patterns);

		auto source = SCDynamicStoreCreateRunLoopSource(nullptr, store, 0);
		CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
		this->storeSource = source;
	}

	// Asks once. Until it is allowed, Wi-Fi network names stay hidden.
	static CLLocationManager* location = nil; // NOLINT
	if (location == nil) {
		location = [CLLocationManager new];
		[location requestWhenInUseAuthorization];
	}

	this->scanTimer.start();
	this->refresh();
}

void MacNetworkBackend::setWifiEnabled(bool enabled) {
	auto* interface = [[CWWiFiClient sharedWiFiClient] interface];
	NSError* error = nil;

	if (![interface setPower:enabled error:&error]) {
		qCWarning(logMacNetwork) << "Could not turn Wi-Fi" << (enabled ? "on:" : "off:")
		                         << QString::fromNSString([error localizedDescription]);
	}

	this->refresh();
}

void MacNetworkBackend::refresh() {
	auto store = static_cast<SCDynamicStoreRef>(this->store);
	if (store == nullptr) return;

	auto interfaces = hardwareInterfaces();
	auto tunnels = activeTunnels(store);

	for (auto it = this->devices.begin(); it != this->devices.end();) {
		auto present = tunnels.contains(it.key())
		            || std::ranges::any_of(interfaces, [&](const InterfaceInfo& info) {
			               return info.name == it.key();
		               });

		if (present) {
			++it;
			continue;
		}

		emit this->deviceRemoved(it.value());
		it.value()->deleteLater();
		this->wiredNetworks.remove(it.key());
		this->wifiNetworks.remove(it.key());
		it = this->devices.erase(it);
	}

	auto wifiPower = false;
	auto wifiPresent = false;

	for (const auto& info: interfaces) {
		auto*& device = this->devices[info.name];
		auto created = device == nullptr;

		if (created) {
			device = info.wifi ? static_cast<NetworkDevice*>(new WifiDevice(this))
			                   : static_cast<NetworkDevice*>(new WiredDevice(this));

			QObject::connect(device, &NetworkDevice::requestDisconnect, this, [this, info] {
				if (!info.wifi) return;
				[[[CWWiFiClient sharedWiFiClient] interfaceWithName:info.name.toNSString()] disassociate];
				this->refresh();
			});
		}

		device->bindableName().setValue(info.name);
		device->bindableAddress().setValue(info.address);

		auto addressed = hasAddress(store, info.name);
		auto link = linkActive(store, info.name);

		device->bindableState().setValue(
		    addressed ? ConnectionState::Connected
				: link    ? ConnectionState::Connecting
				          : ConnectionState::Disconnected
		);

		if (info.wifi) {
			auto* wifi = static_cast<WifiDevice*>(device); // NOLINT
			wifi->bindableMode().setValue(WifiDeviceMode::Station);
			this->refreshWifi(wifi, info.name, addressed);

			auto* interface = [[CWWiFiClient sharedWiFiClient] interfaceWithName:info.name.toNSString()];
			wifiPresent = true;
			wifiPower = wifiPower || [interface powerOn];
		} else {
			auto* wired = static_cast<WiredDevice*>(device); // NOLINT
			wired->bindableHasLink().setValue(link);

			// A wired interface has exactly one network: whatever it is plugged into.
			auto*& network = this->wiredNetworks[info.name];
			if (link && network == nullptr) {
				network = new Network(info.name, device, device);
				device->networkAdded(network);
			} else if (!link && network != nullptr) {
				device->networkRemoved(network);
				network->deleteLater();
				network = nullptr;
			}

			if (network != nullptr) {
				network->bindableConnected().setValue(addressed);
				network->bindableKnown().setValue(true);
				network->bindableState().setValue(
				    addressed ? ConnectionState::Connected : ConnectionState::Connecting
				);
			}
		}

		if (created) emit this->deviceAdded(device);
	}

	// A tunnel only exists while it is up, so it is a device for as long as that.
	for (auto it = tunnels.begin(); it != tunnels.end(); ++it) {
		auto*& device = this->devices[it.key()];
		auto created = device == nullptr;
		if (created) device = new NetworkDevice(DeviceType::Vpn, this);

		device->bindableName().setValue(it.key());
		device->bindableAddress().setValue(it.value());
		device->bindableState().setValue(ConnectionState::Connected);

		if (created) emit this->deviceAdded(device);
	}

	this->bWifiHardwareEnabled = wifiPresent;
	this->bWifiEnabled = wifiPower;
	this->bConnectivity = connectivity(store);
}

void MacNetworkBackend::refreshWifi(
    WifiDevice* device,
    const QString& interfaceName,
    bool addressed
) {
	auto* interface = [[CWWiFiClient sharedWiFiClient] interfaceWithName:interfaceName.toNSString()];
	auto& networks = this->wifiNetworks[interfaceName];

	// What the interface is associated with. The name is nil without permission,
	// while the security and signal are still reported.
	auto associated = [interface powerOn] && [interface wlanChannel] != nil
	               && ([interface ssid] != nil || [interface rssiValue] != 0);
	auto currentName = QString::fromNSString([interface ssid]);
	if (associated && currentName.isEmpty()) currentName = UNNAMED;

	auto seen = QHash<QString, CWNetwork*>();
	for (CWNetwork* found in [interface cachedScanResults]) {
		auto name = QString::fromNSString([found ssid]);
		if (!name.isEmpty()) seen.insert(name, found);
	}

	auto wanted = QList<QString>(seen.keys());
	if (associated && !wanted.contains(currentName)) wanted.append(currentName);

	for (auto it = networks.begin(); it != networks.end();) {
		if (wanted.contains(it.key())) {
			++it;
			continue;
		}

		device->networkRemoved(it.value());
		it.value()->deleteLater();
		it = networks.erase(it);
	}

	for (const auto& name: wanted) {
		auto*& network = networks[name];

		if (network == nullptr) {
			network = new WifiNetwork(name, device, device);
			QPointer<WifiNetwork> guard = network;

			auto connect = [this, interfaceName, name, guard](const QString& psk) {
				auto* interface =
				    [[CWWiFiClient sharedWiFiClient] interfaceWithName:interfaceName.toNSString()];

				CWNetwork* target = nil;
				for (CWNetwork* found in [interface cachedScanResults]) {
					if (QString::fromNSString([found ssid]) == name) target = found;
				}

				if (target == nil) {
					if (guard) emit guard->connectionFailed(ConnectionFailReason::WifiNetworkLost);
					return;
				}

				auto* password = psk.isEmpty() ? nil : psk.toNSString();

				// Association blocks until it succeeded or failed.
				dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
					NSError* error = nil;
					auto ok = [interface associateToNetwork:target password:password error:&error];

					dispatch_async(dispatch_get_main_queue(), ^{
						if (!ok && guard) {
							// macOS reports a missing and a wrong password alike.
							emit guard->connectionFailed(
							    password == nil ? ConnectionFailReason::NoSecrets
									                : ConnectionFailReason::WifiAuthTimeout
							);
						}

						this->refresh();
					});
				});
			};

			QObject::connect(network, &Network::requestConnect, this, [connect] { connect(QString()); });
			QObject::connect(network, &WifiNetwork::requestConnectWithPsk, this, connect);
			QObject::connect(network, &Network::requestDisconnect, this, [this, interfaceName] {
				[[[CWWiFiClient sharedWiFiClient] interfaceWithName:interfaceName.toNSString()]
				    disassociate];
				this->refresh();
			});

			device->networkAdded(network);
		}

		auto current = associated && name == currentName;
		auto* found = seen.value(name);

		network->bindableConnected().setValue(current && addressed);
		network->bindableState().setValue(
		    !current    ? ConnectionState::Disconnected
				: addressed ? ConnectionState::Connected
				            : ConnectionState::Connecting
		);
		network->bindableSignalStrength().setValue(
		    signalStrength(current ? [interface rssiValue] : [found rssiValue])
		);

		if (current) {
			network->bindableSecurity().setValue(securityType([interface security]));
			network->bindableKnown().setValue(true);
		} else if (found != nil) {
			// CWNetwork answers whether it supports a security type, strongest first.
			static const CWSecurity ORDER[] = {
			    kCWSecurityWPA3Enterprise,
			    kCWSecurityWPA3Personal,
			    kCWSecurityWPA2Enterprise,
			    kCWSecurityWPA2Personal,
			    kCWSecurityWPAEnterprise,
			    kCWSecurityWPAPersonal,
			    kCWSecurityOWE,
			    kCWSecurityWEP,
			    kCWSecurityNone,
			};

			auto security = WifiSecurityType::Unknown;
			for (auto candidate: ORDER) {
				if ([found supportsSecurity:candidate]) {
					security = securityType(candidate);
					break;
				}
			}

			network->bindableSecurity().setValue(security);
		}
	}
}

void MacNetworkBackend::scan(const QString& interfaceName) {
	auto* interface = [[CWWiFiClient sharedWiFiClient] interfaceWithName:interfaceName.toNSString()];
	if (interface == nil || ![interface powerOn]) return;

	// Scanning takes seconds and fills the cached results the refresh reads.
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		NSError* error = nil;
		[interface scanForNetworksWithName:nil error:&error];

		dispatch_async(dispatch_get_main_queue(), ^{ this->refresh(); });
	});
}

} // namespace qs::network
