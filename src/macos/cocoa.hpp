#pragma once

#include <qcontainerfwd.h>
#include <qmargins.h>
#include <qrect.h>
#include <qregion.h>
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
void releaseFocus(QWindow* window);

// Limits mouse input to a region of the window without clipping its contents.
// A null region accepts input everywhere.
void setInputRegion(QWindow* window, const QRegion& region);
void clearInputRegion(QWindow* window);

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

// Counter the system increments whenever the clipboard's contents change.
qint64 pasteboardChangeCount();

// If the clipboard's owner marked its contents as private, as password managers
// do by the nspasteboard.org convention.
bool pasteboardIsPrivate();

} // namespace qs::macos
