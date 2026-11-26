import QtQuick
import Quickshell
import Quickshell.Macos

// A live preview of the first screen. Needs the screen recording permission.
FloatingWindow {
	implicitWidth: 660
	implicitHeight: 440
	color: "#0d0d0e"

	ScreencopyView {
		id: view
		anchors.centerIn: parent
		captureSource: Quickshell.screens[0]
		constraintSize: Qt.size(640, 420)
		live: true
		onStopped: console.log("capture stopped: not allowed, or the source is gone")
		onHasContentChanged: console.log("has content", hasContent, "size", sourceSize)
	}
}
