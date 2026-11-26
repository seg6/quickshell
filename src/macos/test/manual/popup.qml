import QtQuick
import Quickshell
import Quickshell.Widgets
import Quickshell.Macos

// A bottom bar with a popup anchored above its centre, a floating window, and a
// clipped rectangle (which needs the Metal variant of the widget shaders).
ShellRoot {
	PanelWindow {
		id: bar
		anchors { left: true; right: true; bottom: true }
		implicitHeight: 36
		color: "#0d0d0e"

		Rectangle {
			id: anchorItem
			anchors.centerIn: parent
			width: 120
			height: 20
			color: "#343330"
		}

		PopupWindow {
			id: popup
			anchor.item: anchorItem
			anchor.edges: Edges.Top
			anchor.gravity: Edges.Top
			implicitWidth: 240
			implicitHeight: 120
			visible: true
			// Half transparent, with what is behind it blurred.
			color: "#800d0d0e"
			BackgroundEffect.blurRegion: Region {}

			ClippingRectangle {
				anchors.fill: parent
				anchors.margins: 12
				radius: 16
				color: "#343330"

				Rectangle {
					width: parent.width
					height: 30
					color: "#ff4a2b"
				}
			}
		}
	}

	FloatingWindow {
		id: floating
		implicitWidth: 260
		implicitHeight: 120
		color: "#e6e1d5"
		title: "Quickshell floating window"
	}

	Timer {
		interval: 1500
		running: true
		onTriggered: console.log(
			"bar", bar.width, bar.height, "popup visible", popup.visible, popup.width, popup.height,
			"floating visible", floating.visible, floating.width, floating.height
		)
	}
}
