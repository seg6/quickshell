import QtQuick
import Quickshell
import Quickshell.Macos

// Covers every screen for three seconds, then unlocks by itself.
// Try to get out while it is up: cmd+tab, cmd+option+escape, Mission Control.
ShellRoot {
	MacSessionLock {
		id: lock

		MacSessionLockSurface {
			color: "#0d0d0e"

			Text {
				anchors.centerIn: parent
				color: "#e6e1d5"
				font.pixelSize: 32
				text: "Locked. Unlocking by itself in a moment."
			}
		}
	}

	Timer { interval: 1500; running: true; onTriggered: { lock.locked = true; report.start() } }
	Timer { id: report; interval: 1000; onTriggered: console.log("locked", lock.locked, "secure", lock.secure) }
	Timer { interval: 4500; running: true; onTriggered: { lock.locked = false; console.log("unlocked") } }
}
