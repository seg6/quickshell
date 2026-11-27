#include "cocoa.hpp"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <objc/runtime.h>
#include <qguiapplication.h>
#include <qhash.h>
#include <qpa/qwindowsysteminterface.h>
#include <qpointer.h>
#include <qscreen.h>
#include <qwindow.h>

// Private window server calls for reading spaces. There is no public equivalent.
extern "C" {
int CGSMainConnectionID(void);
CFArrayRef CGSCopyManagedDisplaySpaces(int connection);
int CGSSetWindowBackgroundBlurRadius(int connection, int window, int radius)
    __attribute__((weak_import));
}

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

// Qt drops pointer movement, and the enter and leave that go with it, whenever
// its application is not active (see mouseMovedImpl in qnsview_mouse.mm). A shell
// is never active, so nothing in a panel would react to the pointer until a
// button is held down. AppKit still delivers the events, as Qt's tracking areas
// are always active, so they are picked up on their way in and handed to Qt,
// right away and not queued behind whatever else is waiting.
QHash<quintptr, QPointer<QWindow>> hoverWindows; // NOLINT
QPointer<QWindow> hoveredWindow;                 // NOLINT
id hoverMonitor = nil;                           // NOLINT

void leaveHovered() {
	if (hoveredWindow)
		QWindowSystemInterface::handleLeaveEvent<QWindowSystemInterface::SynchronousDelivery>(
		    hoveredWindow.data()
		);
	hoveredWindow = nullptr;
}

void trackHover(QWindow* window, NSWindow* native) {
	hoverWindows.insert(reinterpret_cast<quintptr>((__bridge void*) native), window);
	if (hoverMonitor != nil) return;

	auto mask = NSEventMaskMouseMoved | NSEventMaskMouseEntered | NSEventMaskMouseExited;

	hoverMonitor = [NSEvent
	    addLocalMonitorForEventsMatchingMask:mask
	                                 handler:^NSEvent*(NSEvent* event) {
		                                 // Qt handles all of this itself while the application is active.
		                                 if ([NSApp isActive]) return event;

		                                 NSWindow* native = [event window];
		                                 auto window = hoverWindows.value(
		                                     reinterpret_cast<quintptr>((__bridge void*) native)
		                                 );

		                                 if (window == nullptr || window->handle() == nullptr
		                                     || window->flags().testFlag(Qt::WindowTransparentForInput))
		                                 {
			                                 return event;
		                                 }

		                                 if ([event type] == NSEventTypeMouseExited) {
			                                 if (hoveredWindow == window) leaveHovered();
			                                 return event;
		                                 }

		                                 // Window coordinates start at the bottom left, Qt's at the top left.
		                                 auto point = [event locationInWindow];
		                                 auto local = QPointF(
		                                     point.x,
		                                     [[native contentView] frame].size.height - point.y
		                                 );
		                                 auto global = local + QPointF(window->geometry().topLeft());

		                                 if (hoveredWindow != window) {
			                                 leaveHovered();
			                                 hoveredWindow = window;
			                                 QWindowSystemInterface::handleEnterEvent<
			                                     QWindowSystemInterface::SynchronousDelivery>(
			                                     window.data(),
			                                     local,
			                                     global
			                                 );
		                                 }

		                                 if ([event type] == NSEventTypeMouseMoved) {
			                                 QWindowSystemInterface::handleMouseEvent<
			                                     QWindowSystemInterface::SynchronousDelivery>(
			                                     window.data(),
			                                     static_cast<ulong>([event timestamp] * 1000),
			                                     local,
			                                     global,
			                                     Qt::NoButton,
			                                     Qt::NoButton,
			                                     QEvent::MouseMove,
			                                     QGuiApplication::keyboardModifiers()
			                                 );
		                                 }

		                                 return event;
	                                 }];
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

	// macOS slows down applications that are not in front: their timers fire late
	// and in batches, which a shell shows as animation and input that lag. A
	// shell is always in the background and always on screen, so it opts out.
	static id activity = nil; // NOLINT
	if (activity == nil) {
		activity = [[NSProcessInfo processInfo]
		    beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep
		                             | NSActivityLatencyCritical
		                      reason:@"Desktop shell"];
	}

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

namespace {

const char PANEL_KEY = 0; // NOLINT

// Panels in the order they were created, which is the order they stack in:
// macOS puts a window in front of the others at its level whenever it is
// shown, raised to a level or made key, and a shell stacks its windows on
// purpose (a bar's contents above the window that draws its background).
NSPointerArray* panelOrder() {
	static NSPointerArray* order = nil; // NOLINT
	if (order == nil) order = [NSPointerArray weakObjectsPointerArray];
	return order;
}

void restackPanels(NSInteger level) {
	NSWindow* below = nil;

	for (NSWindow* panel in panelOrder()) {
		if (panel == nil || ![panel isVisible] || [panel level] != level) continue;
		if (below != nil) [panel orderWindow:NSWindowAbove relativeTo:[below windowNumber]];
		below = panel;
	}
}

// AppKit moves windows between the normal and the menu bar level out of the
// strip the menu bar takes up, which on a display with a camera housing is the
// whole band beside it, even while the menu bar is hidden. A panel is placed
// where it was asked to be, so its window class stops doing that for panels.
void keepPanelFrames(NSWindow* native) {
	objc_setAssociatedObject(native, &PANEL_KEY, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);

	static NSMutableSet<Class>* patched = nil; // NOLINT
	if (patched == nil) patched = [NSMutableSet set];

	Class cls = [native class];
	if ([patched containsObject:cls]) return;
	[patched addObject:cls];

	auto selector = @selector(constrainFrameRect:toScreen:);
	auto method = class_getInstanceMethod(cls, selector);
	if (method == nullptr) return;

	using Constrain = NSRect (*)(id, SEL, NSRect, NSScreen*);
	auto original = reinterpret_cast<Constrain>(method_getImplementation(method)); // NOLINT

	auto replacement =
	    imp_implementationWithBlock(^NSRect(NSWindow* self, NSRect frame, NSScreen* screen) {
		    if (objc_getAssociatedObject(self, &PANEL_KEY) != nil) return frame;
		    return original(self, selector, frame, screen);
	    });

	// Added to the class itself, so windows of its superclass are left alone.
	if (!class_addMethod(cls, selector, replacement, method_getTypeEncoding(method))) {
		method_setImplementation(method, replacement);
	}
}

} // namespace

void configurePanel(QWindow* window, const PanelOptions& options) {
	NSWindow* native = nativeWindow(window);
	if (native == nil) return;

	keepPanelFrames(native);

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

	auto known = false;
	for (NSWindow* panel in panelOrder()) known = known || panel == native;
	if (!known) [panelOrder() addPointer:(__bridge void*) native];

	// Setting a level moves the window in front of the others there, so it is
	// only done when it changes something, and the stack is put back after.
	if (!known || [native level] != level) [native setLevel:level];

	// Also when the level was already right: this runs when a window is shown,
	// which puts it in front as well.
	restackPanels(level);

	[native setCollectionBehavior:behavior];
	[native setHasShadow:NO];
	[native setMovable:NO];
	[native setHidesOnDeactivate:NO];

	// Left alone, macOS decides pixel by pixel: a click on a transparent part of
	// the window falls through to whatever is below, down to the desktop. Saying
	// either way turns that off, and a region, where there is one, decides instead.
	if (!inputRegions.contains(window)) {
		[native setIgnoresMouseEvents:window->flags().testFlag(Qt::WindowTransparentForInput)];
	}

	trackHover(window, native);

	// Panels are created as Qt::Tool windows, which Qt backs with an NSPanel. A
	// non-activating panel can take the keyboard without this application becoming
	// active, so the application the user was working in stays in front and gets
	// the keyboard back by itself when the panel goes away.
	if ([native isKindOfClass:[NSPanel class]]) {
		auto* panel = static_cast<NSPanel*>(native);
		[panel setStyleMask:[panel styleMask] | NSWindowStyleMaskNonactivatingPanel];

		// Adding the style to an existing window does not reliably tell the window
		// server, and a click would then still activate the application. AppKit
		// does it through this method when a panel is created non-activating.
		auto prevent = NSSelectorFromString(@"_setPreventsActivation:");
		if ([panel respondsToSelector:prevent]) {
			auto* invocation =
			    [NSInvocation invocationWithMethodSignature:[panel methodSignatureForSelector:prevent]];
			[invocation setSelector:prevent];
			[invocation setTarget:panel];
			BOOL yes = YES;
			[invocation setArgument:&yes atIndex:2];
			[invocation invoke];
		}
		[panel setBecomesKeyOnlyIfNeeded:NO];
		[panel setWorksWhenModal:YES];
		// Qt::Tool windows float by default, the level above already decided that.
		[panel setLevel:level];
	}
}

void takeFocus(QWindow* window) {
	NSWindow* native = nativeWindow(window);
	if (native == nil || [native isKeyWindow]) return;

	// Without moving it to the front where it is already on screen: a shell
	// stacks its windows on purpose, and having the keyboard does not change that.
	if ([native isVisible]) [native makeKeyWindow];
	else [native makeKeyAndOrderFront:nil];
}

namespace {

// Takes the window off screen and puts it back where it was among its siblings,
// which is the one thing that reliably makes a window give up the keyboard.
void cycleOffScreen(NSWindow* native) {
	static const char CYCLING = 0; // NOLINT

	// Qt stops drawing a window while it is off screen and shows its last frame
	// when it returns, so the window is kept transparent until a fresh frame
	// had time to arrive. A second cycle within that time must not take the
	// transparency for the window's own, or it would stay invisible for good.
	auto cycling = objc_getAssociatedObject(native, &CYCLING) != nil;
	auto alpha = [native alphaValue];

	if (!cycling) {
		objc_setAssociatedObject(native, &CYCLING, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[native setAlphaValue:0];
	}

	[native orderOut:nil];
	[native orderFront:nil];
	restackPanels([native level]);

	if (cycling) return;

	dispatch_after(
	    dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(120 * NSEC_PER_MSEC)),
	    dispatch_get_main_queue(),
	    ^{
		    [native setAlphaValue:alpha];
		    objc_setAssociatedObject(native, &CYCLING, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	    }
	);
}

} // namespace

bool releaseFocus(QWindow* window) {
	NSWindow* native = nativeWindow(window);
	if (native == nil || ![native isKeyWindow] || ![native isVisible]) return false;

	// A window cannot give up the keyboard by itself, and activating the
	// application in front again does not take it back either (tried: the
	// panel stays key). Leaving the screen does.
	cycleOffScreen(native);
	return true;
}

void setBackgroundBlur(QWindow* window, int radius) {
	NSWindow* native = nativeWindow(window);
	if (native == nil || CGSSetWindowBackgroundBlurRadius == nullptr) return;

	CGSSetWindowBackgroundBlurRadius(
	    CGSMainConnectionID(),
	    static_cast<int>([native windowNumber]),
	    std::max(radius, 0)
	);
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

void clearInputRegion(QWindow* window, bool ignoreMouse) {
	inputRegions.remove(window);

	NSWindow* native = nativeWindow(window);
	if (native != nil) [native setIgnoresMouseEvents:ignoreMouse];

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

namespace {

QImage toQImage(CGImageRef source) {
	if (source == nullptr) return QImage();

	auto width = CGImageGetWidth(source);
	auto height = CGImageGetHeight(source);
	auto image = QImage(
	    static_cast<int>(width),
	    static_cast<int>(height),
	    QImage::Format_ARGB32_Premultiplied
	);

	auto colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	auto context = CGBitmapContextCreate(
	    image.bits(),
	    width,
	    height,
	    8,
	    static_cast<size_t>(image.bytesPerLine()),
	    colorSpace,
	    static_cast<uint32_t>(kCGImageAlphaPremultipliedFirst)
	        | static_cast<uint32_t>(kCGBitmapByteOrder32Host)
	);

	CGColorSpaceRelease(colorSpace);
	if (context == nullptr) return QImage();

	CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
	CGContextRelease(context);
	return image;
}

} // namespace

void captureImage(
    const QString& screenName,
    quint32 windowId,
    bool showCursor,
    std::function<void(const QImage&)> done
) {
	auto finish = [done](const QImage& image) {
		auto copy = image;
		dispatch_async(dispatch_get_main_queue(), ^{ done(copy); });
	};

	if (@available(macOS 14.0, *)) {
		auto* name = screenName.toNSString();

		[SCShareableContent
		    getShareableContentExcludingDesktopWindows:NO
		                           onScreenWindowsOnly:YES
		                             completionHandler:^(SCShareableContent* content, NSError* error) {
			                             if (content == nil || error != nil) {
				                             finish(QImage());
				                             return;
			                             }

			                             SCContentFilter* filter = nil;

			                             if (windowId != 0) {
				                             for (SCWindow* window in [content windows]) {
					                             if ([window windowID] != windowId) continue;
					                             filter = [[SCContentFilter alloc]
					                                 initWithDesktopIndependentWindow:window];
				                             }
			                             } else {
				                             for (NSScreen* screen in [NSScreen screens]) {
					                             if (![[screen localizedName] isEqualToString:name]) continue;

					                             auto number = [[screen deviceDescription][@"NSScreenNumber"]
					                                 unsignedIntValue];

					                             for (SCDisplay* display in [content displays]) {
						                             if ([display displayID] != number) continue;
						                             filter = [[SCContentFilter alloc] initWithDisplay:display
						                                                              excludingWindows:@[]];
					                             }
				                             }
			                             }

			                             if (filter == nil) {
				                             finish(QImage());
				                             return;
			                             }

			                             auto* configuration = [SCStreamConfiguration new];
			                             auto rect = [filter contentRect];
			                             auto scale = [filter pointPixelScale];
			                             [configuration
			                                 setWidth:static_cast<size_t>(rect.size.width * scale)];
			                             [configuration
			                                 setHeight:static_cast<size_t>(rect.size.height * scale)];
			                             [configuration setShowsCursor:showCursor];

			                             [SCScreenshotManager
			                                 captureImageWithFilter:filter
			                                          configuration:configuration
			                                      completionHandler:^(CGImageRef image, NSError*) {
				                                      finish(toQImage(image));
			                                      }];
		                             }];
	} else {
		finish(QImage());
	}
}

qint64 pasteboardChangeCount() { return [[NSPasteboard generalPasteboard] changeCount]; }

bool pasteboardIsPrivate() {
	auto* types = [[NSPasteboard generalPasteboard] types];
	return [types containsObject:@"org.nspasteboard.ConcealedType"] ||
	       [types containsObject:@"org.nspasteboard.TransientType"] ||
	       [types containsObject:@"org.nspasteboard.AutoGeneratedType"];
}

bool isAppRunning(const QString& bundleId) {
	auto* apps = [NSRunningApplication runningApplicationsWithBundleIdentifier:bundleId.toNSString()];
	return [apps count] != 0;
}

bool isAccessibilityTrusted() { return AXIsProcessTrusted(); }

QList<SpaceDisplay> managedSpaces() {
	auto result = QList<SpaceDisplay>();

	NSArray* displays = CFBridgingRelease(CGSCopyManagedDisplaySpaces(CGSMainConnectionID()));
	if (![displays isKindOfClass:[NSArray class]]) return result;

	for (NSDictionary* display in displays) {
		if (![display isKindOfClass:[NSDictionary class]]) continue;

		auto entry = SpaceDisplay();

		// The identifier is the display's UUID, or "Main" when displays share spaces.
		NSString* identifier = display[@"Display Identifier"];
		for (NSScreen* screen in [NSScreen screens]) {
			auto number = [[screen deviceDescription][@"NSScreenNumber"] unsignedIntValue];
			auto uuid = CGDisplayCreateUUIDFromDisplayID(number);
			if (uuid == nullptr) continue;

			NSString* text = CFBridgingRelease(CFUUIDCreateString(nullptr, uuid));
			CFRelease(uuid);

			if ([text isEqualToString:identifier]
			    || ([identifier isEqualToString:@"Main"] && screen == [[NSScreen screens] firstObject]))
			{
				entry.screenName = QString::fromNSString([screen localizedName]);
			}
		}

		auto current = [display[@"Current Space"][@"ManagedSpaceID"] unsignedLongLongValue];

		for (NSDictionary* space in display[@"Spaces"]) {
			auto info = SpaceInfo();
			info.id = [space[@"ManagedSpaceID"] unsignedLongLongValue];
			info.current = info.id == current;
			info.fullscreen = [space[@"type"] intValue] != 0;
			entry.spaces.append(info);
		}

		result.append(entry);
	}

	return result;
}

void onActiveSpaceChanged(std::function<void()> callback) {
	[[[NSWorkspace sharedWorkspace] notificationCenter]
	    addObserverForName:NSWorkspaceActiveSpaceDidChangeNotification
	                object:nil
	                 queue:[NSOperationQueue mainQueue]
	            usingBlock:^(NSNotification*) { callback(); }];
}

bool pressSwitchToDesktop(int number) {
	static const CGKeyCode digits[] = {29, 18, 19, 20, 21, 23, 22, 26, 28, 25}; // kVK_ANSI_0...9
	if (number < 1 || number > 9 || !AXIsProcessTrusted()) return false;

	auto source = CGEventSourceCreate(kCGEventSourceStateHIDSystemState);
	for (auto down: {true, false}) {
		auto event = CGEventCreateKeyboardEvent(source, digits[number], down);
		CGEventSetFlags(event, kCGEventFlagMaskControl);
		CGEventPost(kCGHIDEventTap, event);
		CFRelease(event);
	}

	if (source != nullptr) CFRelease(source);
	return true;
}

QList<WindowInfo> onScreenWindows() {
	auto result = QList<WindowInfo>();

	NSArray* windows = CFBridgingRelease(CGWindowListCopyWindowInfo(
	    kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
	    kCGNullWindowID
	));

	auto ownPid = [[NSRunningApplication currentApplication] processIdentifier];

	for (NSDictionary* window in windows) {
		// Layer 0 holds ordinary windows. Everything else is system furniture.
		if ([window[(__bridge NSString*) kCGWindowLayer] intValue] != 0) continue;

		auto pid = [window[(__bridge NSString*) kCGWindowOwnerPID] intValue];
		if (pid == ownPid) continue;

		auto* app = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
		if (app == nil || [app activationPolicy] != NSApplicationActivationPolicyRegular) continue;

		CGRect bounds;
		CGRectMakeWithDictionaryRepresentation(
		    (__bridge CFDictionaryRef) window[(__bridge NSString*) kCGWindowBounds],
		    &bounds
		);

		// Applications keep tiny helper windows around that are not worth listing.
		if (bounds.size.width < 50 || bounds.size.height < 50) continue;

		auto info = WindowInfo();
		info.id = [window[(__bridge NSString*) kCGWindowNumber] unsignedIntValue];
		info.pid = pid;
		info.appId = QString::fromNSString([app bundleIdentifier]);
		info.appName = QString::fromNSString([app localizedName]);
		info.title = QString::fromNSString(window[(__bridge NSString*) kCGWindowName]);
		// Window bounds already use a top left origin.
		info.geometry = QRect(
		    qRound(bounds.origin.x),
		    qRound(bounds.origin.y),
		    qRound(bounds.size.width),
		    qRound(bounds.size.height)
		);
		info.appActive = [app isActive];
		result.append(info);
	}

	return result;
}

void activateApp(qint64 pid) {
	auto* app =
	    [NSRunningApplication runningApplicationWithProcessIdentifier:static_cast<pid_t>(pid)];
	if (app == nil) return;

	if (@available(macOS 14.0, *)) {
		[NSApp yieldActivationToApplication:app];
		[app activateFromApplication:[NSRunningApplication currentApplication] options:0];
	} else {
		[app activateWithOptions:0];
	}
}

void onActiveAppChanged(std::function<void()> callback) {
	[[[NSWorkspace sharedWorkspace] notificationCenter]
	    addObserverForName:NSWorkspaceDidActivateApplicationNotification
	                object:nil
	                 queue:[NSOperationQueue mainQueue]
	            usingBlock:^(NSNotification*) { callback(); }];
}

} // namespace qs::macos
