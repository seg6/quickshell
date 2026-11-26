#include "notifications.hpp"

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <qdatetime.h>
#include <qdir.h>
#include <qfileinfo.h>
#include <qfilesystemwatcher.h>
#include <qlist.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtimezone.h>
#include <sqlite3.h>

#include "../../core/logcat.hpp"
#include "../../core/model.hpp"

namespace qs::macos::notifications {

namespace {
QS_LOGGING_CATEGORY(logNotifications, "quickshell.macos.notifications", QtWarningMsg);

// Where the notification daemon keeps what it delivered.
QString storePath() {
	return QDir::homePath() + "/Library/Group Containers/group.com.apple.usernoted/db2/db";
}

struct Record {
	qint64 id = 0;
	QString appId;
	QString title;
	QString subtitle;
	QString body;
	QDateTime time;
};

QString text(NSDictionary* dictionary, NSString* key) {
	id value = dictionary[key];
	return [value isKindOfClass:[NSString class]] ? QString::fromNSString(value) : QString();
}

// Records newer than `after`, oldest first. Sets `newest` to the highest record
// id in the store, and returns false if the store could not be read.
bool readRecords(qint64 after, QList<Record>& records, qint64& newest) {
	sqlite3* db = nullptr;
	auto path = storePath().toUtf8();

	if (sqlite3_open_v2(path.constData(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
		sqlite3_close(db);
		return false;
	}

	// The daemon writes to the same store; wait briefly instead of failing.
	sqlite3_busy_timeout(db, 250);

	sqlite3_stmt* statement = nullptr;
	const auto* query = "SELECT record.rec_id, app.identifier, record.data, record.delivered_date "
	                    "FROM record LEFT JOIN app ON app.app_id = record.app_id "
	                    "WHERE record.rec_id > ?1 ORDER BY record.rec_id";

	if (sqlite3_prepare_v2(db, query, -1, &statement, nullptr) != SQLITE_OK) {
		qCDebug(logNotifications) << "Could not query the notification store:" << sqlite3_errmsg(db);
		sqlite3_close(db);
		return false;
	}

	// With nothing seen yet only the newest id is wanted, not the history.
	sqlite3_bind_int64(statement, 1, after);

	while (sqlite3_step(statement) == SQLITE_ROW) {
		auto record = Record();
		record.id = sqlite3_column_int64(statement, 0);
		newest = std::max(newest, record.id);

		const auto* identifier = sqlite3_column_text(statement, 1);
		if (identifier != nullptr) {
			record.appId = QString::fromUtf8(reinterpret_cast<const char*>(identifier)); // NOLINT
		}

		const auto* blob = sqlite3_column_blob(statement, 2);
		auto size = sqlite3_column_bytes(statement, 2);

		if (blob != nullptr && size > 0) {
			auto* data = [NSData dataWithBytes:blob length:static_cast<NSUInteger>(size)];
			id plist = [NSPropertyListSerialization propertyListWithData:data
			                                                     options:NSPropertyListImmutable
			                                                      format:nil
			                                                       error:nil];

			if ([plist isKindOfClass:[NSDictionary class]]) {
				NSDictionary* request = plist[@"req"];
				if ([request isKindOfClass:[NSDictionary class]]) {
					record.title = text(request, @"titl");
					record.subtitle = text(request, @"subt");
					record.body = text(request, @"body");
				}

				if (record.appId.isEmpty()) record.appId = text(plist, @"app");
			}
		}

		// Seconds since the first of January 2001, as Core Data counts.
		auto delivered = sqlite3_column_double(statement, 3);
		if (delivered > 0) {
			record.time =
			    QDateTime::fromSecsSinceEpoch(static_cast<qint64>(delivered) + 978307200, QTimeZone::UTC)
			        .toLocalTime();
		}

		records.append(record);
	}

	sqlite3_finalize(statement);
	sqlite3_close(db);
	return true;
}

} // namespace

void MacNotification::setTracked(bool tracked) {
	if (tracked == this->mTracked) return;
	this->mTracked = tracked;

	if (auto* server = qobject_cast<MacNotificationServer*>(this->parent())) {
		server->track(this, tracked);
	}

	emit this->trackedChanged();
	if (!tracked) emit this->closed();
}

MacNotificationServer::MacNotificationServer(QObject* parent): QObject(parent) {
	this->debounce.setSingleShot(true);
	this->debounce.setInterval(150);
	QObject::connect(&this->debounce, &QTimer::timeout, this, &MacNotificationServer::check);

	auto restart = [this] { this->debounce.start(); };
	QObject::connect(&this->watcher, &QFileSystemWatcher::fileChanged, this, restart);
	QObject::connect(&this->watcher, &QFileSystemWatcher::directoryChanged, this, restart);

	// The store may only become readable later, when the user allows it, and
	// the watcher misses changes while the write-ahead log is being replaced.
	this->pollTimer.setInterval(5000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &MacNotificationServer::check);
	this->pollTimer.start();

	this->check();
}

void MacNotificationServer::track(MacNotification* notification, bool tracked) {
	if (tracked) {
		if (!this->mTracked.valueList().contains(notification))
			this->mTracked.insertObject(notification);
	} else if (this->mTracked.removeObject(notification)) {
		notification->deleteLater();
	}
}

void MacNotificationServer::check() {
	auto records = QList<Record>();
	// Nothing is read out on the first pass: what was there before is history.
	auto first = this->lastSeen == -1;
	auto newest = first ? 0 : this->lastSeen;
	auto ok = readRecords(first ? INT64_MAX - 1 : this->lastSeen, records, newest);

	if (ok && first) {
		// Asked for nothing above, so find where the store currently ends.
		auto all = QList<Record>();
		ok = readRecords(0, all, newest);
		records.clear();
	}

	if (ok != this->mAvailable) {
		this->mAvailable = ok;
		emit this->availableChanged();
	}

	if (!ok) return;

	// Watched once it can be read: the store, and the log new records land in.
	auto store = storePath();
	for (const auto& path: {store, store + "-wal", QFileInfo(store).absolutePath()}) {
		if (!this->watcher.files().contains(path) && !this->watcher.directories().contains(path)) {
			this->watcher.addPath(path);
		}
	}

	this->lastSeen = newest;

	for (const auto& record: records) {
		auto* notification = new MacNotification(this);
		notification->mId = record.id;
		notification->mAppId = record.appId;
		notification->mSummary = record.title;
		notification->mTime = record.time;

		notification->mBody = record.subtitle.isEmpty() ? record.body
		                    : record.body.isEmpty()     ? record.subtitle
		                                                : record.subtitle + "\n" + record.body;

		auto* url = [[NSWorkspace sharedWorkspace]
		    URLForApplicationWithBundleIdentifier:record.appId.toNSString()];

		if (url != nil) {
			notification->mAppIcon = QString::fromNSString([url path]);
			notification->mAppName =
			    QString::fromNSString([[NSFileManager defaultManager] displayNameAtPath:[url path]]);
			if (notification->mAppName.endsWith(".app")) notification->mAppName.chop(4);
		} else {
			notification->mAppName = record.appId;
		}

		emit this->notification(notification);

		// As with NotificationServer, a notification nobody tracked is dropped.
		if (!notification->mTracked) notification->deleteLater();
	}
}

} // namespace qs::macos::notifications
