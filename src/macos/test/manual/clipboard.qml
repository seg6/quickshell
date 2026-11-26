import QtQuick
import Quickshell

// Logs the clipboard text whenever another application changes it.
ShellRoot {
	Connections {
		target: Quickshell
		function onClipboardTextChanged() { console.log("clipboard", JSON.stringify(Quickshell.clipboardText)) }
	}
}
