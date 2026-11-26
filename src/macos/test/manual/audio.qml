import QtQuick
import Quickshell
import Quickshell.Macos

// Logs the audio devices and follows volume and mute changes of the default output.
ShellRoot {
	readonly property MacAudioNode sink: MacAudio.defaultAudioSink

	Component.onCompleted: {
		console.log("nodes", MacAudio.nodes.values.map(n => (n.isSink ? "out:" : "in:") + n.description).join(", "));
		console.log("default sink", sink?.description, "volume", sink?.audio.volume, "muted", sink?.audio.muted);
		console.log("default source", MacAudio.defaultAudioSource?.description);
	}

	Connections {
		target: sink?.audio ?? null
		function onVolumeChanged() { console.log("volume changed", sink.audio.volume) }
		function onMutedChanged() { console.log("muted changed", sink.audio.muted) }
	}
}
