import QtQuick
import Quickshell
import Quickshell.Macos

///! Surface displayed by a MacSessionLock.
/// One is created per screen while a @@MacSessionLock is locked. It is a
/// @@Quickshell.PanelWindow covering the whole screen, so anything that works in
/// a panel works here.
PanelWindow {
	id: surface
	/// Set by @@MacSessionLock.
	required property var modelData
	screen: modelData

	anchors {
		left: true
		right: true
		top: true
		bottom: true
	}

	exclusionMode: ExclusionMode.Ignore
	MacPanel.level: MacPanelLevel.Shield
	MacPanel.keyboardFocus: MacKeyboardFocus.Exclusive
}
