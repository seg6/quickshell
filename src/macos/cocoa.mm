#include "cocoa.hpp"

#import <AppKit/AppKit.h>
#include <qguiapplication.h>
#include <qhash.h>
#include <qpointer.h>
#include <qscreen.h>
#include <qwindow.h>

namespace qs::macos {

namespace {

NSWindow* nativeWindow(QWindow* window) {
	if (window == nullptr || window->handle() == nullptr) return nil;
	auto* view = (__bridge NSView*) reinterpret_cast<void*>(window->winId()); // NOLINT
	return [view window];
}

NSScreen* nativeScreen(QScreen* screen) {
	if (screen == nullptr) return nil;

	// Qt and Cocoa agree on the display name and on the size in points.
	for (NSScreen* candidate in [NSScreen screens]) {
		auto frame = [candidate frame];
		if (QString::fromNSString([candidate localizedName]) == screen->name()
		    && qRound(frame.size.width) == screen->geometry().width()
		    && qRound(frame.size.height) == screen->geometry().height())
		{
			return candidate;
		}
	}

	return nil;
}

// Cocoa's origin is the bottom left of the primary screen, Qt's the top left.
QRect flipRect(NSRect rect) {
	auto primaryHeight = [[[NSScreen screens] firstObject] frame].size.height;

	// Round the edges rather than the size, so adjacent rects neither overlap nor gap.
	auto left = qRound(NSMinX(rect));
	auto right = qRound(NSMaxX(rect));
	auto top = qRound(primaryHeight - NSMaxY(rect));
	auto bottom = qRound(primaryHeight - NSMinY(rect));

	return QRect(left, top, right - left, bottom - top);
}

// The most recently active application other than this one, which is where
// keyboard focus goes back to when no panel wants it anymore.
NSRunningApplication* lastOtherApp = nil; // NOLINT

void noteActiveApp(NSRunningApplication* app) {
	if (app == nil || [app isEqual:[NSRunningApplication currentApplication]]) return;
	lastOtherApp = app;
}

void yieldFocus() {
	if (lastOtherApp == nil || [lastOtherApp isTerminated]) {
		[NSApp deactivate];
		return;
	}

	// Activation is cooperative since macOS 14: the active application has to
	// yield before another one is allowed to take over.
	if (@available(macOS 14.0, *)) {
		[NSApp yieldActivationToApplication:lastOtherApp];
		[lastOtherApp activateFromApplication:[NSRunningApplication currentApplication] options:0];
	} else {
		[lastOtherApp activateWithOptions:0];
	}
}

struct InputRegion {
	QPointer<QWindow> window;
	QRegion region;
};

QHash<QWindow*, InputRegion> inputRegions; // NOLINT
id globalMouseMonitor = nil;               // NOLINT
id localMouseMonitor = nil;                // NOLINT

void applyInputRegions() {
	auto cursor = [NSEvent mouseLocation];
	auto primaryHeight = [[[NSScreen screens] firstObject] frame].size.height;
	auto position = QPoint(qRound(cursor.x), qRound(primaryHeight - cursor.y));

	for (auto it = inputRegions.begin(); it != inputRegions.end();) {
		auto* window = it->window.data();
		NSWindow* native = nativeWindow(window);

		if (window == nullptr || native == nil) {
			it = inputRegions.erase(it);
			continue;
		}

		auto inside = it->region.contains(position - window->geometry().topLeft());
		[native setIgnoresMouseEvents:!inside];
		++it;
	}
}

void updateMouseMonitors() {
	if (!inputRegions.isEmpty() && globalMouseMonitor == nil) {
		auto mask = NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged | NSEventMaskRightMouseDragged;

		// Events delivered to other applications, which is where they go while a
		// window ignores the mouse.
		globalMouseMonitor =
		    [NSEvent addGlobalMonitorForEventsMatchingMask:mask
		                                           handler:^(NSEvent*) { applyInputRegions(); }];

		localMouseMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask
		                                                          handler:^NSEvent*(NSEvent* event) {
			                                                          applyInputRegions();
			                                                          return event;
		                                                          }];
	} else if (inputRegions.isEmpty() && globalMouseMonitor != nil) {
		[NSEvent removeMonitor:globalMouseMonitor];
		[NSEvent removeMonitor:localMouseMonitor];
		globalMouseMonitor = nil;
		localMouseMonitor = nil;
	}
}

} // namespace

void makeAccessoryApp() {
	[NSApplication sharedApplication];
	[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];

	noteActiveApp([[NSWorkspace sharedWorkspace] frontmostApplication]);

	[[[NSWorkspace sharedWorkspace] notificationCenter]
	    addObserverForName:NSWorkspaceDidActivateApplicationNotification
	                object:nil
	                 queue:[NSOperationQueue mainQueue]
	            usingBlock:^(NSNotification* notification) {
		            noteActiveApp([notification userInfo][NSWorkspaceApplicationKey]);
	            }];

	// macOS activates an application when it is launched. A shell starting up
	// should not take the keyboard away from whatever the user is doing.
	__block id launchObserver = [[NSNotificationCenter defaultCenter]
	    addObserverForName:NSApplicationDidBecomeActiveNotification
	                object:nil
	                 queue:[NSOperationQueue mainQueue]
	            usingBlock:^(NSNotification*) {
		            [[NSNotificationCenter defaultCenter] removeObserver:launchObserver];
		            launchObserver = nil;
		            yieldFocus();
	            }];
}

void configurePanel(QWindow* window, const PanelOptions& options) {
	NSWindow* native = nativeWindow(window);
	if (native == nil) return;

	NSInteger level = NSNormalWindowLevel;
	switch (options.level) {
	case PanelLevel::Desktop:
		// Just above Finder's desktop icons, so the panel still receives clicks.
		level = CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) + 1;
		break;
	case PanelLevel::BelowWindows: level = NSNormalWindowLevel - 1; break;
	case PanelLevel::AboveWindows:
		// Below the Dock and the menu bar, so both can still slide over the panel.
		level = CGWindowLevelForKey(kCGDockWindowLevelKey) - 1;
		break;
	case PanelLevel::Overlay:
		// Qt puts popups at the pop-up menu level, which must stay above their parent.
		level = NSPopUpMenuWindowLevel - 1;
		break;
	case PanelLevel::Shield: level = CGShieldingWindowLevel(); break;
	}

	NSWindowCollectionBehavior behavior =
	    NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle;

	if (options.allSpaces) behavior |= NSWindowCollectionBehaviorCanJoinAllSpaces;

	if (options.visibleInFullscreen || options.level >= PanelLevel::Overlay) {
		behavior |= NSWindowCollectionBehaviorFullScreenAuxiliary;
	} else {
		behavior |= NSWindowCollectionBehaviorFullScreenNone;
	}

	[native setLevel:level];
	[native setCollectionBehavior:behavior];
	[native setHasShadow:NO];
	[native setMovable:NO];
	[native setHidesOnDeactivate:NO];

	// Panels are created as Qt::Tool windows, which Qt backs with an NSPanel. A
	// non-activating panel can take the keyboard without this application becoming
	// active, so the application the user was working in stays in front and gets
	// the keyboard back by itself when the panel goes away.
	if ([native isKindOfClass:[NSPanel class]]) {
		auto* panel = static_cast<NSPanel*>(native);
		[panel setStyleMask:[panel styleMask] | NSWindowStyleMaskNonactivatingPanel];
		[panel setBecomesKeyOnlyIfNeeded:NO];
		[panel setWorksWhenModal:YES];
		// Qt::Tool windows float by default, the level above already decided that.
		[panel setLevel:level];
	}
}

void takeFocus(QWindow* window) {
	NSWindow* native = nativeWindow(window);
	if (native == nil) return;

	[native makeKeyAndOrderFront:nil];
}

void releaseFocus(QWindow* window) {
	NSWindow* native = nativeWindow(window);
	if (native == nil || ![native isKeyWindow]) return;

	// A window cannot give up being key by itself. Taking it off screen does, and
	// the keyboard returns to the active application.
	auto visible = [native isVisible];
	[native orderOut:nil];
	if (visible) [native orderFront:nil];
}

void setInputRegion(QWindow* window, const QRegion& region) {
	if (window == nullptr) return;

	if (region.isNull()) {
		clearInputRegion(window);
		return;
	}

	inputRegions.insert(window, InputRegion {.window = window, .region = region});
	updateMouseMonitors();
	applyInputRegions();
}

void clearInputRegion(QWindow* window) {
	if (inputRegions.remove(window)) {
		NSWindow* native = nativeWindow(window);
		if (native != nil) [native setIgnoresMouseEvents:NO];
	}

	updateMouseMonitors();
}

ScreenInfo screenInfo(QScreen* screen) {
	ScreenInfo info;
	if (screen == nullptr) return info;

	info.visibleGeometry = screen->availableGeometry();

	NSScreen* native = nativeScreen(screen);
	if (native == nil) return info;

	auto frame = [native frame];
	auto visible = [native visibleFrame];
	info.visibleGeometry = flipRect(visible);

	auto insets = [native safeAreaInsets];
	info.safeArea = QMargins(
	    qRound(insets.left),
	    qRound(insets.top),
	    qRound(insets.right),
	    qRound(insets.bottom)
	);

	// With the menu bar hidden the visible frame reaches the top of the screen, so
	// fall back to the height the system would use: at least the camera housing.
	auto shown = qRound(NSMaxY(frame) - NSMaxY(visible));
	auto thickness = qRound([[NSStatusBar systemStatusBar] thickness]);
	info.menuBarHeight = qMax(shown, qMax(thickness, info.safeArea.top()));

	auto left = [native auxiliaryTopLeftArea];
	auto right = [native auxiliaryTopRightArea];
	if (!NSIsEmptyRect(left) && !NSIsEmptyRect(right)) {
		info.notchLeftArea = flipRect(left);
		info.notchRightArea = flipRect(right);
	}

	return info;
}

bool setKioskMode(bool enabled) {
	static auto active = false; // NOLINT
	if (enabled == active) return active;

	if (enabled) {
		// Presentation options only apply to a regular application that is in front.
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		[NSApp activateIgnoringOtherApps:YES];

		NSApplicationPresentationOptions options = NSApplicationPresentationHideDock
		                                         | NSApplicationPresentationHideMenuBar
		                                         | NSApplicationPresentationDisableAppleMenu
		                                         | NSApplicationPresentationDisableProcessSwitching
		                                         | NSApplicationPresentationDisableForceQuit
		                                         | NSApplicationPresentationDisableSessionTermination
		                                         | NSApplicationPresentationDisableHideApplication;

		@try {
			[NSApp setPresentationOptions:options];
			active = true;
		} @catch (NSException* exception) {
			// AppKit throws on combinations it does not allow.
			active = false;
		}
	} else {
		[NSApp setPresentationOptions:NSApplicationPresentationDefault];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
		active = false;
		yieldFocus();
	}

	return active;
}

qint64 pasteboardChangeCount() { return [[NSPasteboard generalPasteboard] changeCount]; }

bool pasteboardIsPrivate() {
	auto* types = [[NSPasteboard generalPasteboard] types];
	return [types containsObject:@"org.nspasteboard.ConcealedType"] ||
	       [types containsObject:@"org.nspasteboard.TransientType"] ||
	       [types containsObject:@"org.nspasteboard.AutoGeneratedType"];
}

} // namespace qs::macos
