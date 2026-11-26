import QtQuick
import Quickshell
import Quickshell.Networking

// Logs network devices and their networks, and follows changes.
ShellRoot {
	function dump(): void {
		console.log("backend", NetworkBackendType.toString(Networking.backend), "wifi", Networking.wifiEnabled, "connectivity", NetworkConnectivity.toString(Networking.connectivity));
		for (const device of Networking.devices.values) {
			console.log(" ", DeviceType.toString(device.type), device.name, device.address, ConnectionState.toString(device.state),
				"networks:", device.networks.values.map(n => n.name + (n.connected ? "*" : "") + (n.signalStrength !== undefined ? " " + Math.round(n.signalStrength * 100) + "%" : "")).join(", "));
		}
	}

	Timer { interval: 1500; running: true; onTriggered: dump() }
	Connections { target: Networking; function onConnectivityChanged() { dump() } }
}
