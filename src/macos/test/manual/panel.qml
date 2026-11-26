import QtQuick
import Quickshell
import Quickshell.Macos

// One small labelled panel per MacPanelLevel, plus a focus panel that takes the
// keyboard for a few seconds and hands it back. Screen facts are logged.
ShellRoot {
	MacScreen {
		id: info
		screen: Quickshell.screens[0]
		Component.onCompleted: console.log(
			"screen", screen.name, "safeArea", safeArea.top, safeArea.left, safeArea.right, safeArea.bottom,
			"notch", hasNotch, notchLeftArea, notchRightArea, "menuBar", menuBarHeight, "visible", visibleArea
		)
	}

	component Tag: PanelWindow {
		id: tag
		required property string label
		required property int slot
		anchors { left: true; bottom: true }
		margins { left: 20 + slot * 190; bottom: 80 }
		implicitWidth: 180
		implicitHeight: 40
		exclusionMode: ExclusionMode.Ignore
		color: "#0d0d0e"

		Text {
			anchors.centerIn: parent
			color: "#e6e1d5"
			text: tag.label
		}
	}

	Tag { label: "Desktop"; slot: 0; MacPanel.level: MacPanelLevel.Desktop }
	Tag { label: "BelowWindows"; slot: 1; aboveWindows: false }
	Tag { label: "AboveWindows"; slot: 2 }
	Tag { label: "Overlay"; slot: 3; MacPanel.level: MacPanelLevel.Overlay }

	// Hidden and passing input through until it is asked for, then taking the
	// keyboard as it appears: what a launcher does.
	PanelWindow {
		id: prompt
		visible: false
		mask: visible ? null : nothing

		Region { id: nothing }

		implicitWidth: 420
		implicitHeight: 60
		color: "#0d0d0e"
		MacPanel.level: MacPanelLevel.Overlay
		MacPanel.keyboardFocus: MacKeyboardFocus.Exclusive

		TextInput {
			id: field
			anchors.fill: parent
			anchors.margins: 16
			color: "#e6e1d5"
			focus: true
			onTextChanged: console.log("typed", text)
			Keys.onEscapePressed: prompt.visible = false
		}
	}

	Timer {
		interval: 1500
		running: true
		onTriggered: { prompt.visible = true; check.start() }
	}

	Timer {
		id: check
		interval: 1000
		onTriggered: {
			console.log("focus panel visible", prompt.visible, "field activeFocus", field.activeFocus);
			hide.start();
		}
	}

	// Gives the keyboard up while staying on screen, as an overlay that is
	// always there but only sometimes takes input does.
	Timer {
		id: hide
		interval: 2500
		onTriggered: { prompt.MacPanel.keyboardFocus = MacKeyboardFocus.None; console.log("keyboard given up"); after.start() }
	}

	Timer {
		id: after
		interval: 1000
		onTriggered: { console.log("still visible", prompt.visible, "field activeFocus", field.activeFocus, "window active", prompt.backingWindowVisible); prompt.visible = false }
	}
}
