import QtQuick
import Quickshell
import Quickshell.Macos

// Logs battery state, idle transitions and a global shortcut (ctrl+alt+cmd+f19,
// chosen because nothing uses it).
ShellRoot {
	readonly property MacPowerDevice battery: MacPower.displayDevice

	Component.onCompleted: console.log(
		"battery present", battery.isPresent, "percentage", battery.percentage, "state",
		battery.state, "toEmpty", battery.timeToEmpty, "toFull",
		battery.timeToFull, "health", battery.healthPercentage, "onBattery", MacPower.onBattery
	)

	Timer {
		interval: 1000
		running: true
		onTriggered: console.log("bluetooth enabled", MacBluetooth.enabled, "paired", MacBluetooth.devices.values.length, "connected", MacBluetooth.devices.values.filter(d => d.connected).length)
	}

	IdleMonitor {
		timeout: 2
		onIsIdleChanged: console.log("idle", isIdle)
	}

	IdleInhibitor {
		id: inhibitor
		enabled: true
		Component.onCompleted: console.log("inhibitor enabled", enabled)
	}

	GlobalShortcut {
		shortcut: "ctrl+alt+cmd+f19"
		onPressed: console.log("shortcut pressed")
		onReleased: console.log("shortcut released")
		Component.onCompleted: console.log("shortcut registered", registered)
	}

	GlobalShortcut {
		shortcut: "cmd+nonsense"
		Component.onCompleted: console.log("bad shortcut registered", registered)
	}
}
