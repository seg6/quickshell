#pragma once

#include <qqmlintegration.h>
#include <qtmetamacros.h>

#include "../../bluetooth/bluetooth.hpp"

// The macOS Bluetooth device under the name the Linux module gives it.
struct BluetoothDeviceCompat {
	Q_GADGET;
	QML_FOREIGN(qs::macos::bluetooth::MacBluetoothDevice);
	QML_NAMED_ELEMENT(BluetoothDevice);
	QML_UNCREATABLE("BluetoothDevices cannot be created directly");
};
