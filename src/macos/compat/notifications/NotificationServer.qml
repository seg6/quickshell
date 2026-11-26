import QtQuick
import Quickshell.Macos

// Capabilities a Linux notification server advertises. macOS shows its own
// banners regardless, so these are accepted and have no effect.
MacNotificationServer {
	property bool keepOnReload: true
	property bool persistenceSupported: false
	property bool bodySupported: true
	property bool bodyMarkupSupported: false
	property bool bodyHyperlinksSupported: false
	property bool bodyImagesSupported: false
	property bool actionsSupported: false
	property bool actionIconsSupported: false
	property bool imageSupported: false
	property bool inlineReplySupported: false
	property var extraHints: []
}
