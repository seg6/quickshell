pragma Singleton
import QtQuick
import Quickshell.Macos

QtObject {
	readonly property var displayDevice: MacPower.displayDevice
	readonly property bool onBattery: MacPower.onBattery
	readonly property var devices: QtObject {
		readonly property var values: MacPower.displayDevice.isPresent ? [MacPower.displayDevice] : []
	}
}
