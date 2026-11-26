import QtQuick
import Quickshell
import Quickshell.Macos

// Logs the running media players and follows track and playback changes.
ShellRoot {
	Instantiator {
		model: MacMedia.players
		delegate: Connections {
			required property MacMediaPlayer modelData
			target: modelData
			function onTrackChanged() { console.log(modelData.identity, "track", modelData.trackTitle, "-", modelData.trackArtist, "length", modelData.length, "art", modelData.trackArtUrl) }
			function onPlaybackStateChanged() { console.log(modelData.identity, "playing", modelData.isPlaying, "position", modelData.position) }
			Component.onCompleted: console.log("player", modelData.identity, modelData.desktopEntry)
		}
	}

	Timer { interval: 1000; running: true; onTriggered: console.log("players", MacMedia.players.values.length) }
}
