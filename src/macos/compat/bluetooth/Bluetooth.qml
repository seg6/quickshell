pragma Singleton
import QtQuick
import Quickshell.Macos

QtObject {
	readonly property var devices: MacBluetooth.devices
	readonly property BluetoothAdapter defaultAdapter: BluetoothAdapter {}
	readonly property var adapters: QtObject {
		readonly property var values: [defaultAdapter]
	}
}
