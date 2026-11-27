#pragma once

#include <functional>

#include <qcontainerfwd.h>
#include <qimage.h>
#include <qlist.h>
#include <qmargins.h>
#include <qrect.h>
#include <qregion.h>
#include <qstring.h>
#include <qtypes.h>

class QScreen;
class QWindow;

// Thin C++ wrappers over the Cocoa calls the macOS backend needs, so the rest of
// the backend does not have to be Objective-C++.
namespace qs::macos {

enum class PanelLevel : quint8 {
	Desktop,
	BelowWindows,
	AboveWindows,
	Overlay,
	Shield,
};

struct PanelOptions {
	PanelLevel level = PanelLevel::AboveWindows;
	bool allSpaces = true;
	bool visibleInFullscreen = false;
};

// Runs as an accessory app: no Dock icon, no menu bar, left alone by tiling
// window managers.
void makeAccessoryApp();

// Applies stacking level and space behavior to the native window, if it exists.
void configurePanel(QWindow* window, const PanelOptions& options);

// Gives the window the keyboard without activating this application, and gives
// it up again.
void takeFocus(QWindow* window);
// Returns whether the window had the keyboard.
bool releaseFocus(QWindow* window);

// Blurs what is behind the window. A radius of 0 removes the blur. Uses a private
// window server call, and does nothing if macOS ever stops providing it.
// Blurs what is behind the window. A null region means all of it, and is the
// only case where the radius can be chosen: a shape is blurred by a system
// view, which decides how strongly by itself. A radius of 0 removes the blur.
void setBackgroundBlur(QWindow* window, int radius, const QRegion& region = QRegion());

// Limits mouse input to a region of the window without clipping its contents.
// A null region accepts input everywhere.
void setInputRegion(QWindow* window, const QRegion& region);
void clearInputRegion(QWindow* window, bool ignoreMouse = false);

struct ScreenInfo {
	// Space taken at each edge by the camera housing and rounded corners.
	QMargins safeArea;
	// Height of the menu bar on this screen, whether or not it is hidden.
	qint32 menuBarHeight = 0;
	// The part of the screen not covered by the menu bar and the Dock.
	QRect visibleGeometry;
	// Usable areas left and right of the camera housing. Empty without one.
	QRect notchLeftArea;
	QRect notchRightArea;
};

ScreenInfo screenInfo(QScreen* screen);

// Kiosk mode: this application comes to the front and the Dock, menu bar,
// application switching and force quit are turned off until it is left again.
// Returns whether the system accepted it.
bool setKioskMode(bool enabled);

// If an application with this bundle identifier is running.
bool isAppRunning(const QString& bundleId);

// If the user allowed this application to control the computer (Accessibility).
bool isAccessibilityTrusted();

struct SpaceInfo {
	quint64 id = 0;
	bool current = false;
	// A fullscreen application, which macOS gives a space of its own.
	bool fullscreen = false;
};

struct SpaceDisplay {
	// Matches QScreen::name.
	QString screenName;
	QList<SpaceInfo> spaces;
};

// The spaces of every display, in Mission Control's order. Uses a private call,
// so the result is empty if macOS ever stops providing it.
QList<SpaceDisplay> managedSpaces();

// Calls back whenever the active space changes.
void onActiveSpaceChanged(std::function<void()> callback);

// Presses ctrl and a digit, the system shortcut for "Switch to Desktop N".
// Needs the Accessibility permission, and the shortcuts to be turned on.
bool pressSwitchToDesktop(int number);

struct WindowInfo {
	quint32 id = 0;
	qint64 pid = 0;
	QString appId;
	QString appName;
	// Empty unless the user allowed screen recording, which macOS requires for
	// reading other applications' window titles.
	QString title;
	QRect geometry;
	bool appActive = false;
};

// Ordinary windows of other applications that are on screen, front to back.
QList<WindowInfo> onScreenWindows();

// Brings the application owning the process to the front.
void activateApp(qint64 pid);

// Calls back whenever another application comes to the front.
void onActiveAppChanged(std::function<void()> callback);

// Takes a picture of a screen, or of a window when windowId is not 0, and calls
// back on the main thread. The image is null if it could not be taken, which is
// what happens until the user allows screen recording.
void captureImage(
    const QString& screenName,
    quint32 windowId,
    bool showCursor,
    std::function<void(const QImage&)> done
);

// Counter the system increments whenever the clipboard's contents change.
qint64 pasteboardChangeCount();

// If the clipboard's owner marked its contents as private, as password managers
// do by the nspasteboard.org convention.
bool pasteboardIsPrivate();

} // namespace qs::macos
