#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qtimer.h>
#include <qtmetamacros.h>

namespace qs::macos::permissions {

///! Permissions macOS asks the user for.
/// Several parts of Quickshell only work once the user allowed them in System
/// Settings under Privacy & Security. This reports which are allowed, and asks.
///
/// ```qml
/// Component.onCompleted: {
///   if (!MacPermissions.accessibility) MacPermissions.requestAccessibility()
/// }
/// ```
///
/// macOS remembers a permission for an application's code signature. A build
/// without a signing identity gets a new signature each time, and loses them.
class MacPermissions: public QObject {
	Q_OBJECT;
	// clang-format off
	/// Controlling the computer. Needed by @@MacSystemTray and for switching spaces.
	Q_PROPERTY(bool accessibility READ accessibility NOTIFY changed);
	/// Seeing the screen. Needed by @@ScreencopyView and for window titles in @@ToplevelManager.
	Q_PROPERTY(bool screenRecording READ screenRecording NOTIFY changed);
	/// Reading files of other applications and the system.
	Q_PROPERTY(bool fullDiskAccess READ fullDiskAccess NOTIFY changed);
	/// Location services. Needed for the names of Wi-Fi networks.
	Q_PROPERTY(bool location READ location NOTIFY changed);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacPermissions(QObject* parent = nullptr);

	/// Show the system prompt for accessibility access.
	Q_INVOKABLE static void requestAccessibility();
	/// Show the system prompt for screen recording.
	Q_INVOKABLE static void requestScreenRecording();
	/// Open System Settings where full disk access is given, and show Quickshell in
	/// Finder. macOS has no prompt for this permission: the user has to drag the
	/// application into the list, or add it with the + button, and turn it on.
	Q_INVOKABLE static void requestFullDiskAccess();
	/// Show the system prompt for location services.
	Q_INVOKABLE static void requestLocation();

	[[nodiscard]] bool accessibility() const { return this->mAccessibility; }
	[[nodiscard]] bool screenRecording() const { return this->mScreenRecording; }
	[[nodiscard]] bool fullDiskAccess() const { return this->mFullDiskAccess; }
	[[nodiscard]] bool location() const { return this->mLocation; }

signals:
	void changed();

private slots:
	void refresh();

private:
	bool mAccessibility = false;
	bool mScreenRecording = false;
	bool mFullDiskAccess = false;
	bool mLocation = false;
	QTimer pollTimer;
};

} // namespace qs::macos::permissions
