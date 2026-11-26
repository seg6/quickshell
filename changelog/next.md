## New Features

- Added initial macOS support: Quickshell builds on macOS and `PanelWindow` has a Cocoa backend.
- Added `MacPanel`, an attached object for macOS specific panel properties, and `MacScreen`.
- Quickshell is built as a signed app bundle on macOS.
- Added macOS services to `Quickshell.Macos`: `MacAudio`, `MacPower`, `MacMedia`, `IdleMonitor`, `IdleInhibitor` and `GlobalShortcut`.
- Added `Quickshell.AeroSpace`, and an AeroSpace backend for `Quickshell.WindowManager`.
- `DesktopEntries` lists application bundles on macOS, and icons resolve to application icons.

## Other Changes

- `SystemTrayItem.activate()` now forwards Wayland activation tokens to applications.

## Bug Fixes

- Fixed ScriptModel not sending role updates on changed data that compares equal by key or structure.
- Fixed Hyprland workspaces keeping their old id after Hyprland changes it.
- Fixed desktop entries being parsed incorrectly with trailing whitespace or CRLF line endings.
- Fixed `WlSessionLock.locked` changes not being emitted on unlock.
- Fixed a crash when unplugging a screen being captured by ScreencopyView or trying to capture the fallback screen.
- Fixed most broken qml types in qmlls/qmllint for Qt 6.12.
- Fixed missing thread entry for Pipewire event loop resulting in Pipewire connection failing.
- Fixed Greetd treating responses for a cancelled session as responses for the next one.
- Fixed popups with `ResizeY` adjustment comparing against the wrong screen edge.
- Fixed a failed instance runtime directory being reported as usable.
- Fixed configuring with `-DSOCKETS=OFF`.
- Fixed undefined behavior when ordering plugins.
- Fixed a crash when using `Quickshell.WindowManager` without a window manager backend.
