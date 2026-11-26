#pragma once

#include <qhash.h>
#include <qobject.h>
#include <qproperty.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>

#include "../device.hpp"
#include "../enums.hpp"
#include "../qml.hpp"
#include "../wifi.hpp"
#include "../wired.hpp"

namespace qs::network {

// Network state on macOS, from the system configuration store and CoreWLAN.
//
// Ethernet and Wi-Fi interfaces are reported as devices. macOS only reveals the
// names of Wi-Fi networks to applications allowed to use location services, so
// without that permission the current network is listed without its name and
// no other networks are found.
class MacNetworkBackend: public NetworkBackend {
	Q_OBJECT;

public:
	explicit MacNetworkBackend(QObject* parent = nullptr);
	~MacNetworkBackend() override;
	Q_DISABLE_COPY_MOVE(MacNetworkBackend);

	[[nodiscard]] bool isAvailable() const override { return true; }

	void start();

	// clang-format off
	Q_OBJECT_BINDABLE_PROPERTY(MacNetworkBackend, bool, bWifiEnabled);
	Q_OBJECT_BINDABLE_PROPERTY(MacNetworkBackend, bool, bWifiHardwareEnabled);
	Q_OBJECT_BINDABLE_PROPERTY(MacNetworkBackend, NetworkConnectivity::Enum, bConnectivity);
	// clang-format on

signals:
	void deviceAdded(qs::network::NetworkDevice* device);
	void deviceRemoved(qs::network::NetworkDevice* device);

public slots:
	void setWifiEnabled(bool enabled);
	void refresh();

private:
	void refreshWifi(WifiDevice* device, const QString& interface, bool hasAddress);
	void scan(const QString& interface);

	QHash<QString, NetworkDevice*> devices;
	QHash<QString, Network*> wiredNetworks;
	// Wi-Fi networks by interface, then by name.
	QHash<QString, QHash<QString, WifiNetwork*>> wifiNetworks;
	QTimer scanTimer;
	void* store = nullptr;
	void* storeSource = nullptr;
};

} // namespace qs::network
