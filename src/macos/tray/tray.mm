#include "tray.hpp"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <qlist.h>
#include <qobject.h>
#include <qpointer.h>
#include <qrect.h>
#include <qstring.h>
#include <qtimer.h>

#include "../../core/model.hpp"

namespace qs::macos::tray {

namespace {

id copyAttribute(AXUIElementRef element, CFStringRef attribute) {
	CFTypeRef value = nullptr;
	if (AXUIElementCopyAttributeValue(element, attribute, &value) != kAXErrorSuccess) return nil;
	return CFBridgingRelease(value);
}

QString textAttribute(AXUIElementRef element, CFStringRef attribute) {
	id value = copyAttribute(element, attribute);
	return [value isKindOfClass:[NSString class]] ? QString::fromNSString(value) : QString();
}

QRect frameOf(AXUIElementRef element) {
	id position = copyAttribute(element, kAXPositionAttribute);
	id size = copyAttribute(element, kAXSizeAttribute);
	if (position == nil || size == nil) return QRect();

	CGPoint point = CGPointZero;
	CGSize extent = CGSizeZero;
	AXValueGetValue((__bridge AXValueRef) position, kAXValueTypeCGPoint, &point);
	AXValueGetValue((__bridge AXValueRef) size, kAXValueTypeCGSize, &extent);

	return QRect(qRound(point.x), qRound(point.y), qRound(extent.width), qRound(extent.height));
}

// The menu bar items of one application, or nil if it has none.
NSArray* extrasOf(pid_t pid) {
	auto application = AXUIElementCreateApplication(pid);
	// An application that is busy must not hold up the others.
	AXUIElementSetMessagingTimeout(application, 0.25);

	id bar = copyAttribute(application, CFSTR("AXExtrasMenuBar"));
	CFRelease(application);
	if (bar == nil) return nil;

	return copyAttribute((__bridge AXUIElementRef) bar, kAXChildrenAttribute);
}

QList<TrayItemData> readItems() {
	auto found = QList<TrayItemData>();
	auto ownPid = [[NSRunningApplication currentApplication] processIdentifier];

	for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications]) {
		auto pid = [app processIdentifier];
		if (pid == ownPid || pid <= 0) continue;

		NSArray* extras = extrasOf(pid);
		qint32 index = 0;

		for (id child in extras) {
			auto element = (__bridge AXUIElementRef) child;

			auto data = TrayItemData();
			data.pid = pid;
			data.appId = QString::fromNSString([app bundleIdentifier]);
			data.appName = QString::fromNSString([app localizedName]);
			data.appPath = QString::fromNSString([[app bundleURL] path]);
			data.index = index++;
			data.geometry = frameOf(element);

			data.title = textAttribute(element, kAXTitleAttribute);
			if (data.title.isEmpty()) data.title = textAttribute(element, kAXDescriptionAttribute);

			auto identifier = textAttribute(element, kAXIdentifierAttribute);
			data.id =
			    data.appId + "/" + (identifier.isEmpty() ? QString::number(data.index) : identifier);

			found.append(data);
		}
	}

	// The menu bar fills from the right.
	std::ranges::sort(found, [](const TrayItemData& a, const TrayItemData& b) {
		return a.geometry.x() > b.geometry.x();
	});

	return found;
}

} // namespace

void MacSystemTrayItem::activate() {
	auto pid = static_cast<pid_t>(this->data.pid);
	auto index = this->data.index;

	// Looked up again, as the application may have rebuilt its items since.
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		NSArray* extras = extrasOf(pid);
		if (index < 0 || static_cast<NSUInteger>(index) >= [extras count]) return;
		AXUIElementPerformAction((__bridge AXUIElementRef) extras[index], kAXPressAction);
	});
}

MacSystemTray::MacSystemTray(QObject* parent): QObject(parent) {
	// Applications add and remove items without telling anyone.
	this->pollTimer.setInterval(5000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &MacSystemTray::refresh);
	this->pollTimer.start();

	this->refresh();
}

void MacSystemTray::requestAccess() {
	NSDictionary* options = @{(__bridge NSString*) kAXTrustedCheckOptionPrompt : @YES};
	AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef) options);
}

void MacSystemTray::refresh() {
	auto available = AXIsProcessTrusted();
	if (available != this->mAvailable) {
		this->mAvailable = available;
		emit this->availableChanged();
	}

	if (!available) {
		this->apply({});
		return;
	}

	if (this->refreshing) return;
	this->refreshing = true;

	QPointer<MacSystemTray> self = this;

	// Asking every application takes a while, mostly waiting for answers.
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
		auto found = readItems();

		dispatch_async(dispatch_get_main_queue(), ^{
			if (!self) return;
			self->refreshing = false;
			self->apply(found);
		});
	});
}

void MacSystemTray::apply(const QList<TrayItemData>& found) {
	auto wanted = QList<MacSystemTrayItem*>();

	for (const auto& data: found) {
		const auto& list = this->mItems.valueList();
		auto it =
		    std::ranges::find_if(list, [&](MacSystemTrayItem* item) { return item->id() == data.id; });

		if (it == list.end()) {
			wanted.append(new MacSystemTrayItem(data, this));
			continue;
		}

		auto* item = *it;
		auto changed = item->data.title != data.title || item->data.geometry != data.geometry;
		item->data = data;
		if (changed) emit item->changed();
		wanted.append(item);
	}

	for (auto* item: QList<MacSystemTrayItem*>(this->mItems.valueList())) {
		if (wanted.contains(item)) continue;
		this->mItems.removeObject(item);
		item->deleteLater();
	}

	for (qsizetype i = 0; i != wanted.size(); ++i) {
		auto* item = wanted.at(i);
		auto current = this->mItems.valueList().indexOf(item);
		if (current == i) continue;
		if (current != -1) this->mItems.removeObject(item);
		this->mItems.insertObject(item, i);
	}
}

} // namespace qs::macos::tray
