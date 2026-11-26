pragma Singleton
import QtQuick

// macOS has no power profiles to choose between beyond Low Power Mode.
QtObject {
	property int profile: 1
	readonly property bool hasPerformanceProfile: false
	readonly property int degradationReason: 0
	readonly property var holds: []
}
