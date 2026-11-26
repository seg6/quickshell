pragma Singleton
import QtQuick
import Quickshell.Macos

// The parts of the PipeWire service that have a counterpart in MacAudio.
QtObject {
	readonly property bool ready: MacAudio.ready
	readonly property var nodes: MacAudio.nodes
	readonly property var defaultAudioSink: MacAudio.defaultAudioSink
	readonly property var defaultAudioSource: MacAudio.defaultAudioSource
	// macOS decides which device is the default; a preference is kept but not applied.
	property var preferredDefaultAudioSink: null
	property var preferredDefaultAudioSource: null
	readonly property var links: QtObject {
		readonly property var values: []
	}
	readonly property var linkGroups: QtObject {
		readonly property var values: []
	}
}
