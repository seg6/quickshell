#pragma once

#include <qelapsedtimer.h>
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
#include "../../core/qmlscreen.hpp"

namespace qs::macos::toplevel {

///! Window from another application.
/// The counterpart of @@Quickshell.Wayland.Toplevel, with what macOS allows
/// without controlling other applications:
///
/// - @@title is empty unless the user allowed Quickshell to record the screen,
///   which is what macOS requires for reading other applications' window titles.
/// - @@activate() brings the window's application to the front, not the window itself.
/// - Windows on other spaces and minimized windows are not listed.
class Toplevel: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The bundle identifier of the application, which matches @@Quickshell.DesktopEntry.id.
	/// The window server's number for the window, which is also the id AeroSpace gives it.
	Q_PROPERTY(quint32 id READ windowId CONSTANT);
	Q_PROPERTY(QString appId READ appId CONSTANT);
	/// The name of the application.
	Q_PROPERTY(QString appName READ appName CONSTANT);
	Q_PROPERTY(QString title READ title NOTIFY titleChanged);
	/// If the window belongs to the application that is in front.
	Q_PROPERTY(bool activated READ activated NOTIFY activatedChanged);
	/// The screens the window is on.
	Q_PROPERTY(QList<QuickshellScreenInfo*> screens READ screens NOTIFY geometryChanged);
	/// Position and size of the window, relative to the top left of the main screen.
	Q_PROPERTY(QRect geometry READ geometry NOTIFY geometryChanged);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("Toplevels must be acquired from the ToplevelManager.");

public:
	explicit Toplevel(quint32 id, qint64 pid, QString appId, QString appName, QObject* parent)
	    : QObject(parent)
	    , id(id)
	    , pid(pid)
	    , mAppId(std::move(appId))
	    , mAppName(std::move(appName)) {}

	/// Bring the window's application to the front.
	Q_INVOKABLE void activate();

	[[nodiscard]] quint32 windowId() const { return this->id; }
	[[nodiscard]] QString appId() const { return this->mAppId; }
	[[nodiscard]] QString appName() const { return this->mAppName; }
	[[nodiscard]] QString title() const { return this->mTitle; }
	[[nodiscard]] bool activated() const { return this->mActivated; }
	[[nodiscard]] QList<QuickshellScreenInfo*> screens() const;
	[[nodiscard]] QRect geometry() const { return this->mGeometry; }

	quint32 id;
	qint64 pid;

signals:
	void titleChanged();
	void activatedChanged();
	void geometryChanged();

private:
	QString mAppId;
	QString mAppName;
	QString mTitle;
	bool mActivated = false;
	QRect mGeometry;

	friend class ToplevelManager;
};

class ToplevelManager: public QObject {
	Q_OBJECT;

public:
	static ToplevelManager* instance();

	ObjectModel<Toplevel> toplevels {this};
	Toplevel* activeToplevel = nullptr;

	/// Look every frame for a while, as when windows were seen moving.
	void expectChange();

public slots:
	void refresh();

signals:
	void activeToplevelChanged();

private:
	ToplevelManager();
	void pace(bool changed);

	QTimer pollTimer;
	QElapsedTimer sinceChange;
};

///! Windows of other applications.
/// The counterpart of @@Quickshell.Wayland.ToplevelManager. macOS reports no
/// window events to other applications, so the list is looked at again a few times a second, and every frame while windows are moving
/// and whenever another application comes to the front.
class ToplevelManagerQml: public QObject {
	Q_OBJECT;
	// clang-format off
	/// All windows on screen, front to back.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::toplevel::Toplevel>*);
	Q_PROPERTY(UntypedObjectModel* toplevels READ toplevels CONSTANT);
	/// The frontmost window of the application that is in front. May be null.
	Q_PROPERTY(qs::macos::toplevel::Toplevel* activeToplevel READ activeToplevel NOTIFY activeToplevelChanged);
	// clang-format on
	QML_NAMED_ELEMENT(ToplevelManager);
	QML_SINGLETON;

public:
	explicit ToplevelManagerQml(QObject* parent = nullptr);

	[[nodiscard]] static UntypedObjectModel* toplevels();
	[[nodiscard]] static Toplevel* activeToplevel();

	/// Look at the windows again now, and every frame for a short while after.
	///
	/// For a window manager's integration to call when it learns that windows
	/// are about to move, so the list follows without waiting for its next look.
	Q_INVOKABLE static void expectChange();

signals:
	void activeToplevelChanged();
};

} // namespace qs::macos::toplevel
