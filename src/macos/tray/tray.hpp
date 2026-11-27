#pragma once

#include <qlist.h>
#include <qobject.h>
#include <qqmlintegration.h>
#include <qrect.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"

namespace qs::macos::tray {

// What is read about one menu bar item, on a background thread.
struct TrayItemData {
	QString id;
	qint64 pid = 0;
	QString appId;
	QString appName;
	QString appPath;
	QString title;
	QRect geometry;
	// Position among the items of its application.
	qint32 index = 0;
};

///! An item another application keeps in the menu bar.
/// Mirrors the parts of @@Quickshell.Services.SystemTray.SystemTrayItem that can
/// be read from another application's menu bar item.
class MacSystemTrayItem: public QObject {
	Q_OBJECT;
	// clang-format off
	/// Identifies the item across refreshes.
	Q_PROPERTY(QString id READ id CONSTANT);
	/// What the item calls itself, often empty for items that only show an icon.
	Q_PROPERTY(QString title READ title NOTIFY changed);
	/// The name of the application the item belongs to.
	Q_PROPERTY(QString tooltipTitle READ appName CONSTANT);
	/// The bundle identifier of the application, which matches @@Quickshell.DesktopEntry.id.
	Q_PROPERTY(QString appId READ appId CONSTANT);
	/// An image for the item. This is the application's icon: the picture shown
	/// in the menu bar belongs to the application and cannot be read.
	Q_PROPERTY(QString icon READ icon CONSTANT);
	/// Where the item sits in the menu bar, relative to the top left of the main screen.
	Q_PROPERTY(QRect geometry READ geometry NOTIFY changed);
	/// Always true: a menu bar item opens its own menu when pressed.
	Q_PROPERTY(bool hasMenu READ yes CONSTANT);
	/// Always true, see @@hasMenu.
	Q_PROPERTY(bool onlyMenu READ yes CONSTANT);
	/// Always 1 (active): macOS only has items that are shown. Present for
	/// parity with SystemTrayItem, as is the signal.
	Q_PROPERTY(qint32 status READ active NOTIFY statusChanged);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacSystemTrayItem objects are created by MacSystemTray");

public:
	explicit MacSystemTrayItem(const TrayItemData& data, QObject* parent)
	    : QObject(parent)
	    , data(data) {}

	/// Press the item, which opens its menu where the menu bar is.
	Q_INVOKABLE void activate();
	/// The same as @@activate(), present for parity.
	Q_INVOKABLE void secondaryActivate() { this->activate(); }

	[[nodiscard]] QString id() const { return this->data.id; }
	[[nodiscard]] QString title() const { return this->data.title; }
	[[nodiscard]] QString appName() const { return this->data.appName; }
	[[nodiscard]] QString appId() const { return this->data.appId; }
	[[nodiscard]] QString icon() const { return "image://icon/" + this->data.appPath; }
	[[nodiscard]] QRect geometry() const { return this->data.geometry; }
	[[nodiscard]] bool yes() const { return true; }   // NOLINT
	[[nodiscard]] qint32 active() const { return 1; } // NOLINT

	TrayItemData data;

signals:
	void changed();
	void statusChanged();
};

///! Items other applications keep in the menu bar.
/// The counterpart of @@Quickshell.Services.SystemTray.SystemTray.
///
/// macOS has no interface for this. The items are read, and pressed, through the
/// accessibility interface, which the user has to allow for Quickshell in
/// System Settings under Privacy & Security, Accessibility. Until then @@available
/// is false and @@items is empty.
class MacSystemTray: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If Quickshell is allowed to use the accessibility interface.
	Q_PROPERTY(bool available READ available NOTIFY availableChanged);
	/// The menu bar items of all applications, ordered right to left as the menu bar shows them.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::tray::MacSystemTrayItem>*);
	Q_PROPERTY(UntypedObjectModel* items READ items CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacSystemTray(QObject* parent = nullptr);

	/// Ask macOS to show its prompt for allowing accessibility access.
	Q_INVOKABLE void requestAccess();

	[[nodiscard]] bool available() const { return this->mAvailable; }
	[[nodiscard]] UntypedObjectModel* items() { return &this->mItems; }

	void apply(const QList<TrayItemData>& found);

signals:
	void availableChanged();

public slots:
	void refresh();

private:
	ObjectModel<MacSystemTrayItem> mItems {this};
	bool mAvailable = false;
	bool refreshing = false;
	QTimer pollTimer;
};

} // namespace qs::macos::tray
