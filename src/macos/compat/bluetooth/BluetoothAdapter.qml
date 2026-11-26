import QtQuick
import Quickshell.Macos

// macOS has one controller, and applications cannot switch it or scan with it.
QtObject {
	readonly property string name: "Bluetooth"
	readonly property string adapterId: "default"
	property bool enabled: MacBluetooth.enabled
	property bool discovering: false
	property bool discoverable: false
	property bool pairable: false
	readonly property int state: MacBluetooth.enabled ? 1 : 0
	readonly property var devices: MacBluetooth.devices
}
