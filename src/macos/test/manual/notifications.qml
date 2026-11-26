import QtQuick
import Quickshell
import Quickshell.Macos

// Logs notifications as other applications post them. Needs full disk access.
ShellRoot {
	MacNotificationServer {
		id: server
		onAvailableChanged: console.log("store readable", available)
		onNotification: notification => {
			console.log("notification from", notification.appName, "[" + notification.desktopEntry + "]", "summary:", notification.summary.length, "chars, body:", notification.body.length, "chars, at", notification.time);
			notification.tracked = true;
		}
		Component.onCompleted: console.log("store readable", available)
	}

	Timer {
		interval: 5000
		running: true
		repeat: true
		onTriggered: console.log("tracked", server.trackedNotifications.values.length)
	}
}
