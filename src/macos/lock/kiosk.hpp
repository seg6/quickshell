#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>

namespace qs::macos::lock {

///! Turns off the ways out of an application.
/// While enabled, Quickshell is brought to the front and the Dock, the menu bar,
/// application switching, force quit and logging out are turned off, using the
/// kiosk mode macOS provides for exam and point of sale software.
///
/// Used by @@MacSessionLock. Only one MacKiosk should be enabled at a time.
class MacKiosk: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If kiosk mode is wanted. Defaults to false.
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged);
	/// If macOS accepted kiosk mode.
	Q_PROPERTY(bool active READ active NOTIFY activeChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit MacKiosk(QObject* parent = nullptr): QObject(parent) {}
	~MacKiosk() override;
	Q_DISABLE_COPY_MOVE(MacKiosk);

	[[nodiscard]] bool enabled() const { return this->mEnabled; }
	void setEnabled(bool enabled);

	[[nodiscard]] bool active() const { return this->mActive; }

signals:
	void enabledChanged();
	void activeChanged();

private:
	bool mEnabled = false;
	bool mActive = false;
};

} // namespace qs::macos::lock
