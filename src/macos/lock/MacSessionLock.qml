import QtQuick
import Quickshell
import Quickshell.Macos

///! Screen cover for locking the session on macOS.
/// The counterpart of @@Quickshell.Wayland.WlSessionLock, used the same way:
///
/// ```qml
/// MacSessionLock {
///   id: lock
///
///   MacSessionLockSurface {
///     Button {
///       text: "unlock me"
///       onClicked: lock.locked = false
///     }
///   }
/// }
/// ```
///
/// > [!WARNING] This is a cover, not a security boundary.
/// >
/// > macOS does not let an application replace its lock screen. While locked,
/// > every screen is covered at the level the system reserves for that and the
/// > ways out of the application are turned off (see @@MacKiosk), but Quickshell
/// > still runs inside the unlocked session. If it crashes or is killed, for
/// > example over SSH, the session is open. Keep the system set to require a
/// > password after sleep.
Scope {
	id: lock

	/// If the cover is up. Set to true to lock and to false to unlock.
	property bool locked: false
	/// If every screen is covered and macOS accepted kiosk mode.
	readonly property bool secure: locked && kiosk.active
	/// The surface to show on each screen, which must be a @@MacSessionLockSurface.
	default property Component surface

	MacKiosk {
		id: kiosk
		enabled: lock.locked
	}

	Variants {
		model: lock.locked ? Quickshell.screens : []
		delegate: lock.surface
	}
}
