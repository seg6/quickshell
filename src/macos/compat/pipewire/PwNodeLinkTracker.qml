import QtQuick

// macOS does not expose which application plays to which device.
QtObject {
	property var node: null
	readonly property var linkGroups: []
}
