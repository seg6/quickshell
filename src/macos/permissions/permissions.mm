#include "permissions.hpp"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#import <CoreLocation/CoreLocation.h>
#include <fcntl.h>
#include <qobject.h>
#include <qtimer.h>
#include <unistd.h>

namespace qs::macos::permissions {

namespace {

// Files only readable with full disk access. Trying to open one is also what
// makes macOS list the application under Full Disk Access. Which of them exist
// differs between macOS versions, so being able to open any of them counts.
bool canReadProtectedFiles() {
	NSArray<NSString*>* paths = @[
		@"/Library/Application Support/com.apple.TCC/TCC.db",
		[NSHomeDirectory()
		    stringByAppendingPathComponent:@"Library/Application Support/com.apple.TCC/TCC.db"],
		[NSHomeDirectory() stringByAppendingPathComponent:
		                       @"Library/Group Containers/group.com.apple.usernoted/db2/db"],
	];

	for (NSString* path in paths) {
		auto fd = open([path fileSystemRepresentation], O_RDONLY);
		if (fd == -1) continue;
		close(fd);
		return true;
	}

	return false;
}

CLLocationManager* locationManager() {
	static CLLocationManager* manager = nil; // NOLINT
	if (manager == nil) manager = [CLLocationManager new];
	return manager;
}

} // namespace

MacPermissions::MacPermissions(QObject* parent): QObject(parent) {
	// macOS does not say when the user changes a permission.
	this->pollTimer.setInterval(2000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &MacPermissions::refresh);
	this->pollTimer.start();

	this->refresh();
}

void MacPermissions::refresh() {
	auto accessibility = static_cast<bool>(AXIsProcessTrusted());
	auto screenRecording = static_cast<bool>(CGPreflightScreenCaptureAccess());
	auto fullDiskAccess = canReadProtectedFiles();

	auto status = [locationManager() authorizationStatus];
	auto location = status == kCLAuthorizationStatusAuthorizedAlways
	             || status == kCLAuthorizationStatusAuthorized;

	if (accessibility == this->mAccessibility && screenRecording == this->mScreenRecording
	    && fullDiskAccess == this->mFullDiskAccess && location == this->mLocation)
	{
		return;
	}

	this->mAccessibility = accessibility;
	this->mScreenRecording = screenRecording;
	this->mFullDiskAccess = fullDiskAccess;
	this->mLocation = location;
	emit this->changed();
}

void MacPermissions::requestAccessibility() {
	NSDictionary* options = @{(__bridge NSString*) kAXTrustedCheckOptionPrompt : @YES};
	AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef) options);
}

void MacPermissions::requestScreenRecording() { CGRequestScreenCaptureAccess(); }

void MacPermissions::requestFullDiskAccess() {
	canReadProtectedFiles();

	auto* url = [NSURL
	    URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"];
	[[NSWorkspace sharedWorkspace] openURL:url];

	// The list only offers applications macOS already knows about. Showing this
	// one in Finder lets the user drag it into the list.
	[[NSWorkspace sharedWorkspace]
	    activateFileViewerSelectingURLs:@[ [[NSBundle mainBundle] bundleURL] ]];
}

void MacPermissions::requestLocation() { [locationManager() requestWhenInUseAuthorization]; }

} // namespace qs::macos::permissions
