import QtQuick
import Quickshell
import Quickshell.Widgets
import Quickshell.Macos

// Shows other applications' menu bar items in a floating window. Clicking one
// presses it. Needs the Accessibility permission, which it asks for.
FloatingWindow {
	implicitWidth: 520
	implicitHeight: 80
	color: "#0d0d0e"

	Component.onCompleted: {
		console.log("accessibility allowed", MacSystemTray.available);
		if (!MacSystemTray.available) MacSystemTray.requestAccess();
	}

	Row {
		anchors.centerIn: parent
		spacing: 10

		Repeater {
			model: MacSystemTray.items

			IconImage {
				id: icon
				required property MacSystemTrayItem modelData
				implicitSize: 28
				source: modelData.icon

				MouseArea {
					anchors.fill: parent
					onClicked: icon.modelData.activate()
				}
			}
		}
	}

	Timer {
		interval: 2500
		running: true
		repeat: true
		onTriggered: console.log("items", MacSystemTray.items.values.map(i => i.tooltipTitle + (i.title ? ":" + i.title : "")).join(", "))
	}
}
