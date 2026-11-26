#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::macos::idle {

///! Prevents the display from sleeping.
/// The counterpart of @@Quickshell.Wayland.IdleInhibitor. While enabled, the
/// display does not dim or sleep and the screen does not lock from inactivity.
class IdleInhibitor: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the inhibitor is active. Defaults to false.
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged);
	/// Ignored on macOS, where inhibiting is not tied to a window. Present so
	/// configurations written for Wayland work unchanged.
	Q_PROPERTY(QObject* window READ window WRITE setWindow NOTIFY windowChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit IdleInhibitor(QObject* parent = nullptr): QObject(parent) {}
	~IdleInhibitor() override;
	Q_DISABLE_COPY_MOVE(IdleInhibitor);

	[[nodiscard]] bool enabled() const { return this->mEnabled; }
	void setEnabled(bool enabled);

	[[nodiscard]] QObject* window() const { return this->mWindow; }
	void setWindow(QObject* window);

signals:
	void enabledChanged();
	void windowChanged();

private:
	bool mEnabled = false;
	QObject* mWindow = nullptr;
	quint32 assertion = 0;
};

///! Reports when the user has been idle for a while.
/// The counterpart of @@Quickshell.Wayland.IdleMonitor.
class IdleMonitor: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the monitor is active. Defaults to true.
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged);
	/// Seconds without input after which the user counts as idle. Defaults to 0,
	/// which disables the monitor.
	Q_PROPERTY(qreal timeout READ timeout WRITE setTimeout NOTIFY timeoutChanged);
	/// Ignored on macOS, which reports input activity only. Present so
	/// configurations written for Wayland work unchanged.
	Q_PROPERTY(bool respectInhibitors READ respectInhibitors WRITE setRespectInhibitors NOTIFY respectInhibitorsChanged);
	/// If the user has been idle for at least @@timeout seconds.
	Q_PROPERTY(bool isIdle READ isIdle NOTIFY isIdleChanged);
	// clang-format on
	QML_ELEMENT;

public:
	explicit IdleMonitor(QObject* parent = nullptr);

	[[nodiscard]] bool enabled() const { return this->mEnabled; }
	void setEnabled(bool enabled);

	[[nodiscard]] qreal timeout() const { return this->mTimeout; }
	void setTimeout(qreal timeout);

	[[nodiscard]] bool respectInhibitors() const { return this->mRespectInhibitors; }
	void setRespectInhibitors(bool respect);

	[[nodiscard]] bool isIdle() const { return this->mIsIdle; }

signals:
	void enabledChanged();
	void timeoutChanged();
	void respectInhibitorsChanged();
	void isIdleChanged();

private slots:
	void check();

private:
	void setIdle(bool idle);

	bool mEnabled = true;
	qreal mTimeout = 0;
	bool mRespectInhibitors = true;
	bool mIsIdle = false;
	QTimer timer;
};

} // namespace qs::macos::idle
