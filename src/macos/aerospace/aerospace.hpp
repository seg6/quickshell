#pragma once

#include <functional>

#include <qcontainerfwd.h>
#include <qjsonobject.h>
#include <qobject.h>
#include <qpointer.h>
#include <qprocess.h>
#include <qqmlintegration.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"
#include "../../core/qmlscreen.hpp"

namespace qs::aerospace {

class AeroSpaceIpc;
class AeroSpaceWorkspace;

///! A monitor as seen by AeroSpace.
class AeroSpaceMonitor: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The id AeroSpace gives the monitor, starting at 1.
	Q_PROPERTY(qint32 id READ id CONSTANT);
	/// The name of the monitor.
	Q_PROPERTY(QString name READ name NOTIFY changed);
	/// If this is the monitor with keyboard focus.
	Q_PROPERTY(bool focused READ focused NOTIFY changed);
	/// The workspace currently shown on this monitor. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceWorkspace* activeWorkspace READ activeWorkspace NOTIFY changed);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("AeroSpaceMonitor objects are created by AeroSpace");

public:
	explicit AeroSpaceMonitor(qint32 id, QObject* parent): QObject(parent), mId(id) {}

	[[nodiscard]] qint32 id() const { return this->mId; }
	[[nodiscard]] QString name() const { return this->mName; }
	[[nodiscard]] bool focused() const { return this->mFocused; }
	[[nodiscard]] AeroSpaceWorkspace* activeWorkspace() const { return this->mActiveWorkspace; }

signals:
	void changed();

private:
	qint32 mId;
	QString mName;
	bool mFocused = false;
	// Workspaces, windows and monitors are refreshed separately, so what one
	// points to may be gone before it is told. These go null instead of dangling.
	QPointer<AeroSpaceWorkspace> mActiveWorkspace;

	friend class AeroSpaceIpc;
};

///! An AeroSpace workspace.
class AeroSpaceWorkspace: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The name of the workspace, which is also how AeroSpace identifies it.
	Q_PROPERTY(QString name READ name CONSTANT);
	/// If this is the workspace with keyboard focus.
	Q_PROPERTY(bool focused READ focused NOTIFY changed);
	/// If the workspace is currently shown on its monitor.
	Q_PROPERTY(bool active READ active NOTIFY changed);
	/// The monitor the workspace is assigned to. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceMonitor* monitor READ monitor NOTIFY changed);
	/// The number of windows on the workspace.
	Q_PROPERTY(qint32 windowCount READ windowCount NOTIFY changed);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("AeroSpaceWorkspace objects are created by AeroSpace");

public:
	explicit AeroSpaceWorkspace(QString name, QObject* parent)
	    : QObject(parent)
	    , mName(std::move(name)) {}

	[[nodiscard]] QString name() const { return this->mName; }
	[[nodiscard]] bool focused() const { return this->mFocused; }
	[[nodiscard]] bool active() const { return this->mActive; }
	[[nodiscard]] AeroSpaceMonitor* monitor() const { return this->mMonitor; }
	[[nodiscard]] qint32 windowCount() const { return this->mWindowCount; }

	/// Switch to this workspace.
	Q_INVOKABLE void activate();

signals:
	void changed();

private:
	QString mName;
	bool mFocused = false;
	bool mActive = false;
	QPointer<AeroSpaceMonitor> mMonitor;
	qint32 mWindowCount = 0;

	friend class AeroSpaceIpc;
};

///! A window managed by AeroSpace.
class AeroSpaceWindow: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The window id, as used by AeroSpace commands.
	Q_PROPERTY(qint64 id READ id CONSTANT);
	/// The title of the window.
	Q_PROPERTY(QString title READ title NOTIFY changed);
	/// The name of the application the window belongs to.
	Q_PROPERTY(QString appName READ appName NOTIFY changed);
	/// The bundle identifier of the application, which matches @@Quickshell.DesktopEntry.id.
	Q_PROPERTY(QString appId READ appId NOTIFY changed);
	/// The process id of the application.
	Q_PROPERTY(qint64 pid READ pid NOTIFY changed);
	/// The workspace the window is on. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceWorkspace* workspace READ workspace NOTIFY changed);
	/// How the window is laid out, such as `h_tiles`, `v_accordion` or `floating`.
	Q_PROPERTY(QString layout READ layout NOTIFY changed);
	/// If this is the window with keyboard focus.
	Q_PROPERTY(bool focused READ focused NOTIFY changed);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("AeroSpaceWindow objects are created by AeroSpace");

public:
	explicit AeroSpaceWindow(qint64 id, QObject* parent): QObject(parent), mId(id) {}

	[[nodiscard]] qint64 id() const { return this->mId; }
	[[nodiscard]] QString title() const { return this->mTitle; }
	[[nodiscard]] QString appName() const { return this->mAppName; }
	[[nodiscard]] QString appId() const { return this->mAppId; }
	[[nodiscard]] qint64 pid() const { return this->mPid; }
	[[nodiscard]] AeroSpaceWorkspace* workspace() const { return this->mWorkspace; }
	[[nodiscard]] QString layout() const { return this->mLayout; }
	[[nodiscard]] bool focused() const { return this->mFocused; }

	/// Focus this window, switching workspace if needed.
	Q_INVOKABLE void activate();
	/// Close this window.
	Q_INVOKABLE void close();
	/// Move this window to the given workspace.
	Q_INVOKABLE void moveToWorkspace(const QString& workspace);

signals:
	void changed();

private:
	qint64 mId;
	QString mTitle;
	QString mAppName;
	QString mAppId;
	qint64 mPid = 0;
	QPointer<AeroSpaceWorkspace> mWorkspace;
	QString mLayout;
	bool mFocused = false;

	friend class AeroSpaceIpc;
};

///! An event from AeroSpace's event stream.
class AeroSpaceEvent: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The name of the event, such as `focus-changed` or `focused-workspace-changed`.
	Q_PROPERTY(QString name READ name CONSTANT);
	/// The fields of the event.
	Q_PROPERTY(QJsonObject data READ data CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("AeroSpaceEvent objects are created by AeroSpace");

public:
	[[nodiscard]] QString name() const { return this->mName; }
	[[nodiscard]] QJsonObject data() const { return this->mData; }

	QString mName;
	QJsonObject mData;
};

// Talks to the AeroSpace server through its command line client.
class AeroSpaceIpc: public QObject {
	Q_OBJECT;

public:
	static AeroSpaceIpc* instance();

	[[nodiscard]] ObjectModel<AeroSpaceWorkspace>* workspaces() { return &this->mWorkspaces; }
	[[nodiscard]] ObjectModel<AeroSpaceWindow>* windows() { return &this->mWindows; }
	[[nodiscard]] ObjectModel<AeroSpaceMonitor>* monitors() { return &this->mMonitors; }

	[[nodiscard]] bool available() const { return this->mAvailable; }
	[[nodiscard]] QString mode() const { return this->mMode; }
	[[nodiscard]] AeroSpaceWorkspace* focusedWorkspace() const { return this->mFocusedWorkspace; }
	[[nodiscard]] AeroSpaceWindow* focusedWindow() const { return this->mFocusedWindow; }
	[[nodiscard]] AeroSpaceMonitor* focusedMonitor() const { return this->mFocusedMonitor; }

	[[nodiscard]] qint32 pollInterval() const { return this->pollTimer.interval(); }
	void setPollInterval(qint32 interval);

	void dispatch(const QStringList& arguments);
	void refresh();

	[[nodiscard]] AeroSpaceWorkspace* findWorkspace(const QString& name) const;
	[[nodiscard]] AeroSpaceMonitor* findMonitor(qint32 id) const;

signals:
	void rawEvent(qs::aerospace::AeroSpaceEvent* event);
	// Monitors and workspaces were refreshed.
	void stateChanged();
	void availableChanged();
	void modeChanged();
	void focusedWorkspaceChanged();
	void focusedWindowChanged();
	void focusedMonitorChanged();
	void pollIntervalChanged();

private slots:
	void onEventOutput();
	void onEventStreamFinished();

private:
	explicit AeroSpaceIpc();

	void startEventStream();
	void setAvailable(bool available);
	void query(const QStringList& arguments, std::function<void(const QByteArray&)> callback);
	void ask(
	    const QStringList& arguments,
	    std::function<void(bool ok, const QByteArray& output)> callback
	);
	void refreshWindows();
	void foretell(const QString& event, const QJsonObject& data);
	void settleFocus(AeroSpaceWorkspace* focused);
	void applyMonitors(const QByteArray& json);
	void applyWorkspaces(const QByteArray& json);
	void applyWindows(const QByteArray& json);
	void applyFocusedWindow(const QByteArray& json);

	QString program;
	QProcess eventStream;
	QTimer retryTimer;
	QTimer pollTimer;
	QTimer refreshDebounce;
	bool refreshing = false;
	bool refreshWanted = false;
	bool mAvailable = false;
	QString mMode;
	qint64 focusedWindowId = -1;

	ObjectModel<AeroSpaceWorkspace> mWorkspaces {this};
	ObjectModel<AeroSpaceWindow> mWindows {this};
	ObjectModel<AeroSpaceMonitor> mMonitors {this};
	QPointer<AeroSpaceWorkspace> mFocusedWorkspace;
	QPointer<AeroSpaceWindow> mFocusedWindow;
	QPointer<AeroSpaceMonitor> mFocusedMonitor;
};

///! AeroSpace window manager integration.
/// State and control of the [AeroSpace] tiling window manager, the counterpart of
/// @@Quickshell.I3.I3 and @@Quickshell.Hyprland.Hyprland.
///
/// AeroSpace reports focus, workspace and new window events as they happen. It has
/// no event for a window closing or changing its title, so windows are also
/// refreshed every @@pollInterval milliseconds.
///
/// [AeroSpace]: https://github.com/nikitabobko/AeroSpace
class AeroSpaceQml: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the AeroSpace server is running and reachable.
	Q_PROPERTY(bool available READ available NOTIFY availableChanged);
	/// All workspaces, in AeroSpace's order.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::aerospace::AeroSpaceWorkspace>*);
	Q_PROPERTY(UntypedObjectModel* workspaces READ workspaces CONSTANT);
	/// All windows AeroSpace manages.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::aerospace::AeroSpaceWindow>*);
	Q_PROPERTY(UntypedObjectModel* windows READ windows CONSTANT);
	/// All monitors.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::aerospace::AeroSpaceMonitor>*);
	Q_PROPERTY(UntypedObjectModel* monitors READ monitors CONSTANT);
	/// The workspace with keyboard focus. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceWorkspace* focusedWorkspace READ focusedWorkspace NOTIFY focusedWorkspaceChanged);
	/// The window with keyboard focus. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceWindow* focusedWindow READ focusedWindow NOTIFY focusedWindowChanged);
	/// The monitor with keyboard focus. May be null.
	Q_PROPERTY(qs::aerospace::AeroSpaceMonitor* focusedMonitor READ focusedMonitor NOTIFY focusedMonitorChanged);
	/// The current binding mode, `main` by default.
	Q_PROPERTY(QString mode READ mode NOTIFY modeChanged);
	/// How often windows are refreshed, in milliseconds. 0 disables polling.
	/// Defaults to 2000.
	Q_PROPERTY(qint32 pollInterval READ pollInterval WRITE setPollInterval NOTIFY pollIntervalChanged);
	// clang-format on
	QML_NAMED_ELEMENT(AeroSpace);
	QML_SINGLETON;

public:
	explicit AeroSpaceQml();

	/// Run an AeroSpace command, written as on the command line.
	///
	/// ```qml
	/// AeroSpace.dispatch("workspace 3")
	/// ```
	Q_INVOKABLE static void dispatch(const QString& command);
	/// Run an AeroSpace command given as a list of arguments, for arguments that
	/// contain spaces.
	Q_INVOKABLE static void dispatchArgs(const QStringList& arguments);
	/// Refresh all state now.
	Q_INVOKABLE static void refresh();
	/// The AeroSpace monitor showing the given screen. May be null.
	Q_INVOKABLE static qs::aerospace::AeroSpaceMonitor* monitorFor(QuickshellScreenInfo* screen);
	/// Find a workspace by name. May be null.
	Q_INVOKABLE static qs::aerospace::AeroSpaceWorkspace* findWorkspace(const QString& name);

	[[nodiscard]] static bool available();
	[[nodiscard]] static UntypedObjectModel* workspaces();
	[[nodiscard]] static UntypedObjectModel* windows();
	[[nodiscard]] static UntypedObjectModel* monitors();
	[[nodiscard]] static AeroSpaceWorkspace* focusedWorkspace();
	[[nodiscard]] static AeroSpaceWindow* focusedWindow();
	[[nodiscard]] static AeroSpaceMonitor* focusedMonitor();
	[[nodiscard]] static QString mode();
	[[nodiscard]] static qint32 pollInterval();
	static void setPollInterval(qint32 interval);

signals:
	/// Emitted for every event AeroSpace sends.
	void rawEvent(qs::aerospace::AeroSpaceEvent* event);
	void availableChanged();
	void focusedWorkspaceChanged();
	void focusedWindowChanged();
	void focusedMonitorChanged();
	void modeChanged();
	void pollIntervalChanged();
};

} // namespace qs::aerospace
