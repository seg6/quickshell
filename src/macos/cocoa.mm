#include "cocoa.hpp"

#import <AppKit/AppKit.h>
#include <qwindow.h>

namespace qs::macos {

void makeAccessoryApp() {
	[NSApplication sharedApplication];
	[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
}

void configurePanel(QWindow* window, bool aboveWindows, bool focusable) {
	if (window == nullptr || window->handle() == nullptr) return;

	auto* view = reinterpret_cast<NSView*>(window->winId()); // NOLINT
	NSWindow* native = [view window];
	if (native == nil) return;

	// Just above Finder's desktop icons so the page still receives clicks.
	NSInteger level =
	    aboveWindows ? NSStatusWindowLevel : CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) + 1;
	[native setLevel:level];
	[native setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces
	                              | NSWindowCollectionBehaviorStationary
	                              | NSWindowCollectionBehaviorIgnoresCycle |
	                              NSWindowCollectionBehaviorFullScreenAuxiliary];
	[native setHasShadow:NO];
	[native setMovable:NO];
	[native setHidesOnDeactivate:NO];
	(void) focusable;
}

} // namespace qs::macos
