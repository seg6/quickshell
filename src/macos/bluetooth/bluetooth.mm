#include "bluetooth.hpp"

#import <Foundation/Foundation.h>
#import <IOBluetooth/IOBluetooth.h>
#include <qlist.h>
#include <qobject.h>
#include <qpointer.h>
#include <qstring.h>
#include <qtimer.h>

#include "../../core/model.hpp"

namespace qs::macos::bluetooth {

namespace {

IOBluetoothDevice* nativeDevice(const QString& address) {
	return [IOBluetoothDevice deviceWithAddressString:address.toNSString()];
}

} // namespace

void MacBluetoothDevice::setConnected(bool connected) {
	if (connected) this->connect();
	else this->disconnect();
}

void MacBluetoothDevice::connect() {
	auto* device = nativeDevice(this->mAddress);
	QPointer<MacBluetoothDevice> self = this;

	// Opening a connection waits for the device to answer.
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		[device openConnection];

		dispatch_async(dispatch_get_main_queue(), ^{
			if (auto* bluetooth = self ? qobject_cast<MacBluetooth*>(self->parent()) : nullptr) {
				bluetooth->refresh();
			}
		});
	});
}

void MacBluetoothDevice::disconnect() {
	[nativeDevice(this->mAddress) closeConnection];

	if (auto* bluetooth = qobject_cast<MacBluetooth*>(this->parent())) bluetooth->refresh();
}

MacBluetooth::MacBluetooth(QObject* parent): QObject(parent) {
	// Connections made elsewhere, such as from the menu bar, send no notification
	// an application can rely on, so the list is polled.
	this->pollTimer.setInterval(3000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &MacBluetooth::refresh);
	this->pollTimer.start();

	this->refresh();
}

void MacBluetooth::refresh() {
	auto enabled =
	    [[IOBluetoothHostController defaultController] powerState] == kBluetoothHCIPowerStateON;

	if (enabled != this->mEnabled) {
		this->mEnabled = enabled;
		emit this->enabledChanged();
	}

	auto wanted = QList<MacBluetoothDevice*>();

	for (IOBluetoothDevice* native in [IOBluetoothDevice pairedDevices]) {
		auto address = QString::fromNSString([native addressString]);
		if (address.isEmpty()) continue;

		const auto& list = this->mDevices.valueList();
		auto it = std::ranges::find_if(list, [&](MacBluetoothDevice* device) {
			return device->address() == address;
		});

		auto* device = it != list.end() ? *it : new MacBluetoothDevice(address, this);
		auto name = QString::fromNSString([native name]);
		auto connected = enabled && [native isConnected];

		if (device->mName != name || device->mConnected != connected) {
			device->mName = name;
			device->mConnected = connected;
			emit device->changed();
		}

		wanted.append(device);
	}

	for (auto* device: QList<MacBluetoothDevice*>(this->mDevices.valueList())) {
		if (wanted.contains(device)) continue;
		this->mDevices.removeObject(device);
		device->deleteLater();
	}

	for (auto* device: wanted) {
		if (!this->mDevices.valueList().contains(device)) this->mDevices.insertObject(device);
	}
}

} // namespace qs::macos::bluetooth
