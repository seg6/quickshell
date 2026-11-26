import QtQuick
import Quickshell
import Quickshell.Widgets

// Lists installed applications with their icons. Clicking one launches it.
FloatingWindow {
	implicitWidth: 420
	implicitHeight: 560
	color: "#0d0d0e"

	ListView {
		anchors.fill: parent
		anchors.margins: 12
		spacing: 6
		clip: true
		model: DesktopEntries.applications

		delegate: Row {
			id: row
			required property DesktopEntry modelData
			spacing: 10

			IconImage {
				implicitSize: 28
				source: Quickshell.iconPath(row.modelData.icon)
			}

			Text {
				anchors.verticalCenter: parent.verticalCenter
				color: "#e6e1d5"
				text: row.modelData.name + "  ·  " + row.modelData.id

				MouseArea {
					anchors.fill: parent
					onClicked: row.modelData.execute()
				}
			}
		}
	}

	Timer {
		interval: 1500
		running: true
		onTriggered: {
			const apps = DesktopEntries.applications.values;
			console.log("applications", apps.length);
			console.log("sample", apps.slice(0, 4).map(a => a.name + "=" + a.id).join(", "));
			const kitty = DesktopEntries.heuristicLookup("net.kovidgoyal.kitty");
			console.log("lookup kitty", kitty?.name, kitty?.command, Quickshell.iconPath(kitty?.icon ?? "", true));
			console.log("missing icon check", JSON.stringify(Quickshell.iconPath("/nonexistent.app", true)));
		}
	}
}
