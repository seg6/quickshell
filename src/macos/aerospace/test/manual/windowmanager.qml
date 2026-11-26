import QtQuick
import Quickshell
import Quickshell.WindowManager

// Logs what the generic WindowManager module reports through the AeroSpace backend.
ShellRoot {
	function dump(): void {
		console.log("windowsets", WindowManager.windowsets.map(w => w.name + (w.active ? "*" : "")).join(" "));
		console.log("projections", WindowManager.windowsetProjections.map(p => p.screens.map(s => s.name).join("+") + ":" + p.windowsets.length).join(" "));
		const projection = WindowManager.screenProjection(Quickshell.screens[0]);
		console.log("screen projection", projection.windowsets.map(w => w.name).join(" "));
	}

	Timer { interval: 1500; running: true; onTriggered: dump() }
	Timer {
		interval: 2200
		running: true
		onTriggered: {
			const others = WindowManager.windowsets.filter(w => !w.active);
			console.log("activating", others.length ? others[0].name : "nothing to activate");
			if (others.length) others[0].activate();
		}
	}
	Timer { interval: 3200; running: true; onTriggered: dump() }
}
