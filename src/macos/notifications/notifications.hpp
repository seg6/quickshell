#pragma once

#include <qdatetime.h>
#include <qfilesystemwatcher.h>
#include <qlist.h>
#include <qobject.h>
#include <qqmlintegration.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"

namespace qs::macos::notifications {

///! A notification another application posted.
/// Mirrors the parts of @@Quickshell.Services.Notifications.Notification that
/// can be read on macOS. It is a copy of what the system showed: expiring or
/// dismissing it here does not remove it from Notification Centre.
class MacNotification: public QObject {
	Q_OBJECT;
	// clang-format off
	/// Identifies the notification in the system's store.
	Q_PROPERTY(qint64 id READ id CONSTANT);
	/// If the notification is still in @@MacNotificationServer.trackedNotifications.
	/// Setting this to false removes it from there.
	Q_PROPERTY(bool tracked READ tracked WRITE setTracked NOTIFY trackedChanged);
	/// The name of the application that posted it.
	Q_PROPERTY(QString appName READ appName CONSTANT);
	/// The posting application itself, usable as an icon through @@Quickshell.Quickshell.iconPath().
	Q_PROPERTY(QString appIcon READ appIcon CONSTANT);
	/// The bundle identifier of the posting application, which matches @@Quickshell.DesktopEntry.id.
	Q_PROPERTY(QString desktopEntry READ desktopEntry CONSTANT);
	/// The title.
	Q_PROPERTY(QString summary READ summary CONSTANT);
	/// The subtitle and text, on separate lines if both are present.
	Q_PROPERTY(QString body READ body CONSTANT);
	/// When the notification was posted.
	Q_PROPERTY(QDateTime time READ time CONSTANT);
	/// Always -1: macOS does not say how long a notification should stay.
	Q_PROPERTY(qreal expireTimeout READ expireTimeout CONSTANT);
	/// Always false. Present for parity with Notification.
	Q_PROPERTY(bool transient READ transient CONSTANT);
	/// Always false. Present for parity with Notification.
	Q_PROPERTY(bool resident READ transient CONSTANT);
	/// Always empty: a notification cannot be answered from here.
	Q_PROPERTY(QList<QObject*> actions READ actions CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacNotification objects are created by MacNotificationServer");

public:
	explicit MacNotification(QObject* parent = nullptr): QObject(parent) {}

	/// Stop tracking the notification, as if it had timed out.
	Q_INVOKABLE void expire() { this->setTracked(false); }
	/// Stop tracking the notification, as if the user had dismissed it.
	Q_INVOKABLE void dismiss() { this->setTracked(false); }

	[[nodiscard]] qint64 id() const { return this->mId; }
	[[nodiscard]] bool tracked() const { return this->mTracked; }
	void setTracked(bool tracked);
	[[nodiscard]] QString appName() const { return this->mAppName; }
	[[nodiscard]] QString appIcon() const { return this->mAppIcon; }
	[[nodiscard]] QString desktopEntry() const { return this->mAppId; }
	[[nodiscard]] QString summary() const { return this->mSummary; }
	[[nodiscard]] QString body() const { return this->mBody; }
	[[nodiscard]] QDateTime time() const { return this->mTime; }
	[[nodiscard]] qreal expireTimeout() const { return -1; }     // NOLINT
	[[nodiscard]] bool transient() const { return false; }       // NOLINT
	[[nodiscard]] QList<QObject*> actions() const { return {}; } // NOLINT

signals:
	void trackedChanged();
	/// The notification is no longer tracked.
	void closed();

private:
	qint64 mId = 0;
	bool mTracked = false;
	QString mAppId;
	QString mAppName;
	QString mAppIcon;
	QString mSummary;
	QString mBody;
	QDateTime mTime;

	friend class MacNotificationServer;
};

///! Notifications other applications post on macOS.
/// The counterpart of @@Quickshell.Services.Notifications.NotificationServer.
///
/// macOS does not let an application take the place of Notification Centre, so
/// this does not receive notifications: it reads them from the system's store as
/// they arrive. That store is only readable once the user gave Quickshell full
/// disk access (see @@MacPermissions), and the system still shows its own
/// banners. Notifications cannot be answered or dismissed from here.
///
/// ```qml
/// MacNotificationServer {
///   onNotification: notification => notification.tracked = true
/// }
/// ```
class MacNotificationServer: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the system's store can be read.
	Q_PROPERTY(bool available READ available NOTIFY availableChanged);
	/// Notifications that were marked as tracked and not expired or dismissed since.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::notifications::MacNotification>*);
	Q_PROPERTY(UntypedObjectModel* trackedNotifications READ trackedNotifications CONSTANT);
	// clang-format on
	QML_ELEMENT;

public:
	explicit MacNotificationServer(QObject* parent = nullptr);

	[[nodiscard]] bool available() const { return this->mAvailable; }
	[[nodiscard]] UntypedObjectModel* trackedNotifications() { return &this->mTracked; }

	void track(MacNotification* notification, bool tracked);

signals:
	/// A notification arrived. Set its `tracked` property to keep it, or it is
	/// destroyed once the handler returns.
	void notification(qs::macos::notifications::MacNotification* notification);
	void availableChanged();

private slots:
	void check();

private:
	ObjectModel<MacNotification> mTracked {this};
	bool mAvailable = false;
	// Records up to this one have been seen. -1 until the store was first read.
	qint64 lastSeen = -1;
	QFileSystemWatcher watcher;
	QTimer pollTimer;
	QTimer debounce;
};

} // namespace qs::macos::notifications
