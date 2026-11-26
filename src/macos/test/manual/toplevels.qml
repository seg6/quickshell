import QtQuick
import Quickshell
import Quickshell.Macos
import Quickshell.WindowManager

// Logs other applications' windows, and the workspaces the generic
// WindowManager module reports (AeroSpace's, or macOS's own spaces).
ShellRoot {
	Timer {
		interval: 1500
		running: true
		onTriggered: {
			console.log("toplevels", ToplevelManager.toplevels.values.map(t => t.appName + "[" + t.appId + "]" + (t.activated ? "*" : "") + " " + t.geometry.width + "x" + t.geometry.height + " on " + t.screens.map(s => s.name).join("+")).join(", "));
			console.log("active", ToplevelManager.activeToplevel?.appName);
			console.log("windowsets", WindowManager.windowsets.map(w => w.name + (w.active ? "*" : "") + (w.canActivate ? "" : "!")).join(" "));
		}
	}
}
