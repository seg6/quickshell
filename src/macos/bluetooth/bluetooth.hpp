#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"

namespace qs::macos::bluetooth {

///! A paired Bluetooth device.
/// Mirrors the parts of @@Quickshell.Bluetooth.BluetoothDevice macOS exposes.
class MacBluetoothDevice: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The hardware address of the device.
	Q_PROPERTY(QString address READ address CONSTANT);
	/// The name of the device.
	Q_PROPERTY(QString name READ name NOTIFY changed);
	/// If the device is connected. Setting this property connects or disconnects.
	Q_PROPERTY(bool connected READ connected WRITE setConnected NOTIFY changed);
	/// Always true: only paired devices are listed.
	Q_PROPERTY(bool paired READ paired CONSTANT);
	/// The same as @@name. Present for parity with BluetoothDevice.
	Q_PROPERTY(QString deviceName READ name NOTIFY changed);
	/// 1 while connected and 0 otherwise, matching BluetoothDeviceState.
	Q_PROPERTY(qint32 state READ state NOTIFY changed);
	/// Always true, as @@paired. Present for parity with BluetoothDevice.
	Q_PROPERTY(bool bonded READ paired CONSTANT);
	/// Always true: macOS trusts every device it is paired with.
	Q_PROPERTY(bool trusted READ paired CONSTANT);
	/// Always false. Present for parity with BluetoothDevice.
	Q_PROPERTY(bool blocked READ no CONSTANT);
	/// Always false: devices are paired in System Settings.
	Q_PROPERTY(bool pairing READ no CONSTANT);
	/// Always false: macOS does not tell applications a device's charge.
	Q_PROPERTY(bool batteryAvailable READ no CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacBluetoothDevice objects are created by MacBluetooth");

public:
	explicit MacBluetoothDevice(QString address, QObject* parent)
	    : QObject(parent)
	    , mAddress(std::move(address)) {}

	[[nodiscard]] QString address() const { return this->mAddress; }
	[[nodiscard]] QString name() const { return this->mName; }
	[[nodiscard]] bool connected() const { return this->mConnected; }
	void setConnected(bool connected);
	[[nodiscard]] bool paired() const { return true; } // NOLINT
	[[nodiscard]] bool no() const { return false; }    // NOLINT
	[[nodiscard]] qint32 state() const { return this->mConnected ? 1 : 0; }

	Q_INVOKABLE void connect();
	Q_INVOKABLE void disconnect();

signals:
	void changed();

private:
	QString mAddress;
	QString mName;
	bool mConnected = false;

	friend class MacBluetooth;
};

///! Bluetooth on macOS.
/// The counterpart of @@Quickshell.Bluetooth.Bluetooth, for paired devices.
/// macOS has no public call for turning Bluetooth on or off, so @@enabled is
/// read only.
class MacBluetooth: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If Bluetooth is turned on.
	Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged);
	/// The paired devices.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::bluetooth::MacBluetoothDevice>*);
	Q_PROPERTY(UntypedObjectModel* devices READ devices CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacBluetooth(QObject* parent = nullptr);

	[[nodiscard]] bool enabled() const { return this->mEnabled; }
	[[nodiscard]] UntypedObjectModel* devices() { return &this->mDevices; }

signals:
	void enabledChanged();

public slots:
	void refresh();

private:
	ObjectModel<MacBluetoothDevice> mDevices {this};
	bool mEnabled = false;
	QTimer pollTimer;
};

} // namespace qs::macos::bluetooth
