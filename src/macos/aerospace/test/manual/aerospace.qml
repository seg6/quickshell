import QtQuick
import Quickshell
import Quickshell.AeroSpace

// Logs AeroSpace state and every event it sends.
ShellRoot {
	function dump(): void {
		console.log(
			"available", AeroSpace.available, "mode", AeroSpace.mode,
			"focused workspace", AeroSpace.focusedWorkspace?.name,
			"monitor", AeroSpace.focusedMonitor?.name,
			"window", AeroSpace.focusedWindow?.appName
		);
		console.log("workspaces", AeroSpace.workspaces.values.map(w => w.name + (w.active ? "*" : "") + "(" + w.windowCount + ")").join(" "));
		console.log("windows", AeroSpace.windows.values.map(w => w.appName + "@" + w.workspace?.name).join(", "));
		console.log("monitorFor screen 0", AeroSpace.monitorFor(Quickshell.screens[0])?.id);
	}

	Connections {
		target: AeroSpace
		function onRawEvent(event) { console.log("event", event.name, JSON.stringify(event.data)) }
	}

	Timer { interval: 1500; running: true; onTriggered: dump() }
	Timer { interval: 2500; running: true; onTriggered: AeroSpace.dispatch("workspace 7") }
	Timer { interval: 3500; running: true; onTriggered: { dump(); AeroSpace.dispatch("workspace-back-and-forth") } }
	Timer { interval: 4500; running: true; onTriggered: dump() }
}
