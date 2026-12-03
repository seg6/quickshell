#include "aerospace.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <functional>
#include <utility>

#include <qbytearray.h>
#include <qcontainerfwd.h>
#include <qfileinfo.h>
#include <qjsonarray.h>
#include <qjsondocument.h>
#include <qjsonobject.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qprocess.h>
#include <qset.h>
#include <qstandardpaths.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/logcat.hpp"
#include "../../core/model.hpp"
#include "../../core/qmlscreen.hpp"
#include "../toplevel/toplevel.hpp"

namespace qs::aerospace {

namespace {
QS_LOGGING_CATEGORY(logAeroSpace, "quickshell.aerospace", QtWarningMsg);

// A shell started at login has a minimal PATH that leaves out Homebrew.
QString findProgram() {
	auto found = QStandardPaths::findExecutable("aerospace");
	if (!found.isEmpty()) return found;

	for (const auto* candidate: {"/opt/homebrew/bin/aerospace", "/usr/local/bin/aerospace"}) {
		if (QFileInfo::exists(candidate)) return candidate;
	}

	return QString();
}

// Reconciles a model with the rows of a query, keyed by one field, keeping
// existing objects so bindings to them survive a refresh.
template <typename T, typename K>
void syncModel(
    ObjectModel<T>& model,
    const QJsonArray& rows,
    const std::function<K(const QJsonObject&)>& rowKey,
    const std::function<K(T*)>& objectKey,
    const std::function<T*(const K&)>& create
) {
	auto wanted = QList<T*>();

	for (const auto& value: rows) {
		auto key = rowKey(value.toObject());
		const auto& list = model.valueList();
		auto it = std::ranges::find_if(list, [&](T* object) { return objectKey(object) == key; });
		wanted.push_back(it != list.end() ? *it : create(key));
	}

	for (auto* object: QList<T*>(model.valueList())) {
		if (wanted.contains(object)) continue;
		model.removeObject(object);
		object->deleteLater();
	}

	for (qsizetype i = 0; i != wanted.size(); ++i) {
		auto* object = wanted.at(i);
		auto current = model.valueList().indexOf(object);
		if (current == i) continue;
		if (current != -1) model.removeObject(object);
		model.insertObject(object, i);
	}
}

} // namespace

void AeroSpaceWorkspace::activate() {
	AeroSpaceIpc::instance()->dispatch({"workspace", this->mName});
}

void AeroSpaceWindow::activate() {
	AeroSpaceIpc::instance()->dispatch({"focus", "--window-id", QString::number(this->mId)});
}

void AeroSpaceWindow::close() {
	AeroSpaceIpc::instance()->dispatch({"close", "--window-id", QString::number(this->mId)});
}

void AeroSpaceWindow::moveToWorkspace(const QString& workspace) {
	AeroSpaceIpc::instance()->dispatch(
	    {"move-node-to-workspace", "--window-id", QString::number(this->mId), workspace}
	);
}

AeroSpaceIpc* AeroSpaceIpc::instance() {
	static auto* instance = new AeroSpaceIpc(); // NOLINT
	return instance;
}

AeroSpaceIpc::AeroSpaceIpc(): program(findProgram()) {
	// clang-format off
	QObject::connect(&this->eventStream, &QProcess::readyReadStandardOutput, this, &AeroSpaceIpc::onEventOutput);
	QObject::connect(&this->eventStream, &QProcess::finished, this, &AeroSpaceIpc::onEventStreamFinished);
	QObject::connect(&this->eventStream, &QProcess::errorOccurred, this, &AeroSpaceIpc::onEventStreamFinished);
	// clang-format on

	this->retryTimer.setSingleShot(true);
	this->retryTimer.setInterval(3000);
	QObject::connect(&this->retryTimer, &QTimer::timeout, this, &AeroSpaceIpc::startEventStream);

	// Only windows change without an event, so only they are asked for again.
	this->pollTimer.setInterval(2000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &AeroSpaceIpc::refreshWindows);

	// Events arrive in bursts. What is read in one go is covered by one refresh,
	// which starts at once; a refresh already under way is followed by another.
	this->refreshDebounce.setSingleShot(true);
	this->refreshDebounce.setInterval(0);
	QObject::connect(&this->refreshDebounce, &QTimer::timeout, this, &AeroSpaceIpc::refresh);

	if (this->program.isEmpty()) {
		qCWarning(logAeroSpace) << "The aerospace command was not found.";
		return;
	}

	this->startEventStream();
}

void AeroSpaceIpc::startEventStream() {
	if (this->eventStream.state() != QProcess::NotRunning) return;
	this->eventStream.start(this->program, {"subscribe", "--all"});
}

void AeroSpaceIpc::onEventStreamFinished() {
	// Without the server the client exits right away. Keep looking for it.
	this->setAvailable(false);
	if (!this->retryTimer.isActive()) this->retryTimer.start();
}

void AeroSpaceIpc::setAvailable(bool available) {
	if (available == this->mAvailable) return;
	this->mAvailable = available;

	if (available) {
		if (this->pollTimer.interval() > 0) this->pollTimer.start();
	} else {
		this->pollTimer.stop();
	}

	emit this->availableChanged();
}

void AeroSpaceIpc::setPollInterval(qint32 interval) {
	interval = std::max(interval, 0);
	if (interval == this->pollTimer.interval()) return;

	this->pollTimer.setInterval(interval);
	if (interval == 0) this->pollTimer.stop();
	else if (this->mAvailable) this->pollTimer.start();

	emit this->pollIntervalChanged();
}

void AeroSpaceIpc::onEventOutput() {
	while (this->eventStream.canReadLine()) {
		auto line = this->eventStream.readLine().trimmed();
		if (line.isEmpty()) continue;

		auto object = QJsonDocument::fromJson(line).object();
		auto name = object.value("_event").toString();
		if (name.isEmpty()) continue;

		this->setAvailable(true);
		qCDebug(logAeroSpace) << "Event" << name;

		if (name == "mode-changed") {
			auto mode = object.value("mode").toString();
			if (mode != this->mMode) {
				this->mMode = mode;
				emit this->modeChanged();
			}
		}

		auto event = AeroSpaceEvent();
		event.mName = name;
		event.mData = object;
		emit this->rawEvent(&event);

		this->foretell(name, object);

		// What the event moved is about to move on screen too.
		qs::macos::toplevel::ToplevelManager::instance()->expectChange();
		this->refreshDebounce.start();
	}
}

void AeroSpaceIpc::ask(
    const QStringList& arguments,
    std::function<void(bool ok, const QByteArray& output)> callback
) {
	auto* process = new QProcess(this);
	auto answered = std::make_shared<bool>(false);
	auto answer = [process, answered, callback = std::move(callback)](bool ok) {
		if (*answered) return;
		*answered = true;
		callback(ok, ok ? process->readAllStandardOutput() : QByteArray());
		process->deleteLater();
	};

	QObject::connect(process, &QProcess::finished, this, [answer](int exitCode) {
		answer(exitCode == 0);
	});
	QObject::connect(process, &QProcess::errorOccurred, this, [answer] { answer(false); });

	process->start(this->program, arguments);
}

void AeroSpaceIpc::query(
    const QStringList& arguments,
    std::function<void(const QByteArray&)> callback
) {
	this->ask(arguments, [callback = std::move(callback)](bool ok, const QByteArray& output) {
		if (ok) callback(output);
	});
}

void AeroSpaceIpc::dispatch(const QStringList& arguments) {
	if (this->program.isEmpty() || arguments.isEmpty()) return;

	// AeroSpace sends an event for most changes, but not for all of them.
	this->query(arguments, [this](const QByteArray&) { this->refreshDebounce.start(); });
}

namespace {
const QStringList MONITORS = {"list-monitors", "--json", "--format", "%{monitor-id}%{monitor-name}"};
const QStringList WORKSPACES = {
    "list-workspaces",
    "--all",
    "--json",
    "--format",
    "%{workspace}%{monitor-id}%{workspace-is-focused}%{workspace-is-visible}",
};
const QStringList FOCUSED = {"list-windows", "--focused", "--json", "--format", "%{window-id}"};
const QStringList WINDOWS = {
    "list-windows",
    "--all",
    "--json",
    "--format",
    "%{window-id}%{app-name}%{app-bundle-id}%{app-pid}%{window-title}%{workspace}%{window-layout}",
};
} // namespace

void AeroSpaceIpc::refresh() {
	if (this->program.isEmpty()) return;

	if (this->refreshing) {
		this->refreshWanted = true;
		return;
	}

	this->refreshing = true;
	this->refreshWanted = false;

	// All four are asked at once and applied together: monitors first and windows
	// last, as each refers to the one before, and nothing sees half of a change.
	struct Answers {
		std::array<QByteArray, 4> output;
		int waiting = 4;
		bool ok = true;
	};

	auto answers = std::make_shared<Answers>();
	const std::array<const QStringList*, 4> questions = {&MONITORS, &WORKSPACES, &FOCUSED, &WINDOWS};

	for (size_t i = 0; i != questions.size(); ++i) {
		this->ask(*questions.at(i), [this, answers, i](bool ok, const QByteArray& output) {
			// No window in focus is an error to the command, not to the refresh.
			if (ok || i == 2) answers->output.at(i) = output;
			else answers->ok = false;

			if (--answers->waiting != 0) return;

			if (answers->ok) {
				this->applyMonitors(answers->output.at(0));
				this->applyWorkspaces(answers->output.at(1));
				this->applyFocusedWindow(answers->output.at(2));
				this->applyWindows(answers->output.at(3));
			}

			this->refreshing = false;
			if (this->refreshWanted) this->refresh();
		});
	}
}

void AeroSpaceIpc::refreshWindows() {
	if (this->program.isEmpty() || this->refreshing) return;

	this->query(WINDOWS, [this](const QByteArray& windows) {
		// A full refresh that started since has newer answers on the way.
		if (!this->refreshing) this->applyWindows(windows);
	});
}

AeroSpaceWorkspace* AeroSpaceIpc::findWorkspace(const QString& name) const {
	for (auto* workspace: this->mWorkspaces.valueList()) {
		if (workspace->name() == name) return workspace;
	}

	return nullptr;
}

AeroSpaceMonitor* AeroSpaceIpc::findMonitor(qint32 id) const {
	for (auto* monitor: this->mMonitors.valueList()) {
		if (monitor->id() == id) return monitor;
	}

	return nullptr;
}

void AeroSpaceIpc::applyMonitors(const QByteArray& json) {
	auto rows = QJsonDocument::fromJson(json).array();

	syncModel<AeroSpaceMonitor, qint32>(
	    this->mMonitors,
	    rows,
	    [](const QJsonObject& row) { return row.value("monitor-id").toInt(); },
	    [](AeroSpaceMonitor* monitor) { return monitor->id(); },
	    [this](const qint32& id) { return new AeroSpaceMonitor(id, this); }
	);

	for (const auto& value: rows) {
		auto row = value.toObject();
		auto* monitor = this->findMonitor(row.value("monitor-id").toInt());
		auto name = row.value("monitor-name").toString();

		if (monitor->mName != name) {
			monitor->mName = name;
			emit monitor->changed();
		}
	}
}

void AeroSpaceIpc::applyWorkspaces(const QByteArray& json) {
	auto rows = QJsonDocument::fromJson(json).array();

	syncModel<AeroSpaceWorkspace, QString>(
	    this->mWorkspaces,
	    rows,
	    [](const QJsonObject& row) { return row.value("workspace").toString(); },
	    [](AeroSpaceWorkspace* workspace) { return workspace->name(); },
	    [this](const QString& name) { return new AeroSpaceWorkspace(name, this); }
	);

	AeroSpaceWorkspace* focused = nullptr;

	for (const auto& value: rows) {
		auto row = value.toObject();
		auto* workspace = this->findWorkspace(row.value("workspace").toString());
		auto* monitor = this->findMonitor(row.value("monitor-id").toInt());
		auto isFocused = row.value("workspace-is-focused").toBool();
		auto isActive = row.value("workspace-is-visible").toBool();

		if (workspace->mFocused != isFocused || workspace->mActive != isActive
		    || workspace->mMonitor != monitor)
		{
			workspace->mFocused = isFocused;
			workspace->mActive = isActive;
			workspace->mMonitor = monitor;
			emit workspace->changed();
		}

		if (isFocused) focused = workspace;
	}

	this->settleFocus(focused);
}

// Brings monitors and what is in focus in line with the workspaces.
void AeroSpaceIpc::settleFocus(AeroSpaceWorkspace* focused) {
	for (auto* monitor: this->mMonitors.valueList()) {
		AeroSpaceWorkspace* active = nullptr;
		for (auto* workspace: this->mWorkspaces.valueList()) {
			if (workspace->mMonitor == monitor && workspace->mActive) active = workspace;
		}

		auto isFocused = focused != nullptr && focused->mMonitor == monitor;

		if (monitor->mActiveWorkspace != active || monitor->mFocused != isFocused) {
			monitor->mActiveWorkspace = active;
			monitor->mFocused = isFocused;
			emit monitor->changed();
		}
	}

	if (focused != this->mFocusedWorkspace) {
		this->mFocusedWorkspace = focused;
		emit this->focusedWorkspaceChanged();
	}

	auto* focusedMonitor = focused ? focused->mMonitor.data() : nullptr;
	if (focusedMonitor != this->mFocusedMonitor) {
		this->mFocusedMonitor = focusedMonitor;
		emit this->focusedMonitorChanged();
	}

	emit this->stateChanged();
}

// An event says what came into focus, and the refresh that follows it takes as
// long again as the change did. What the event alone settles is shown at once.
void AeroSpaceIpc::foretell(const QString& event, const QJsonObject& data) {
	if (event == "focused-workspace-changed" || event == "focused-monitor-changed"
	    || event == "focus-changed")
	{
		auto* focused = this->findWorkspace(data.value("workspace").toString());

		if (focused != nullptr && !focused->mFocused) {
			for (auto* workspace: this->mWorkspaces.valueList()) {
				auto isFocused = workspace == focused;
				auto isActive = isFocused
				             || (workspace->mActive && workspace->mMonitor != focused->mMonitor);

				if (workspace->mFocused == isFocused && workspace->mActive == isActive) continue;
				workspace->mFocused = isFocused;
				workspace->mActive = isActive;
				emit workspace->changed();
			}

			this->settleFocus(focused);
		}
	}

	if (event == "focus-changed") {
		auto id = data.value("windowId").toInteger(-1);
		this->focusedWindowId = id;
		AeroSpaceWindow* focused = nullptr;

		for (auto* window: this->mWindows.valueList()) {
			auto isFocused = window->id() == id;
			if (isFocused) focused = window;
			if (window->mFocused == isFocused) continue;
			window->mFocused = isFocused;
			emit window->changed();
		}

		if (focused != this->mFocusedWindow) {
			this->mFocusedWindow = focused;
			emit this->focusedWindowChanged();
		}
	}
}

void AeroSpaceIpc::applyFocusedWindow(const QByteArray& json) {
	auto rows = QJsonDocument::fromJson(json).array();
	this->focusedWindowId =
	    rows.isEmpty() ? -1 : rows.first().toObject().value("window-id").toInteger(-1);
}

void AeroSpaceIpc::applyWindows(const QByteArray& json) {
	auto rows = QJsonDocument::fromJson(json).array();

	syncModel<AeroSpaceWindow, qint64>(
	    this->mWindows,
	    rows,
	    [](const QJsonObject& row) { return row.value("window-id").toInteger(); },
	    [](AeroSpaceWindow* window) { return window->id(); },
	    [this](const qint64& id) { return new AeroSpaceWindow(id, this); }
	);

	auto counts = QHash<AeroSpaceWorkspace*, qint32>();
	AeroSpaceWindow* focused = nullptr;
	const auto& windows = this->mWindows.valueList();

	for (const auto& value: rows) {
		auto row = value.toObject();
		auto id = row.value("window-id").toInteger();
		auto it = std::ranges::find_if(windows, [&](AeroSpaceWindow* w) { return w->id() == id; });
		if (it == windows.end()) continue;
		auto* window = *it;

		auto title = row.value("window-title").toString();
		auto appName = row.value("app-name").toString();
		auto appId = row.value("app-bundle-id").toString();
		auto pid = row.value("app-pid").toInteger();
		auto* workspace = this->findWorkspace(row.value("workspace").toString());
		auto layout = row.value("window-layout").toString();
		auto isFocused = id == this->focusedWindowId;

		if (window->mTitle != title || window->mAppName != appName || window->mAppId != appId
		    || window->mPid != pid || window->mWorkspace != workspace || window->mLayout != layout
		    || window->mFocused != isFocused)
		{
			window->mTitle = title;
			window->mAppName = appName;
			window->mAppId = appId;
			window->mPid = pid;
			window->mWorkspace = workspace;
			window->mLayout = layout;
			window->mFocused = isFocused;
			emit window->changed();
		}

		if (workspace != nullptr) counts[workspace]++;
		if (isFocused) focused = window;
	}

	for (auto* workspace: this->mWorkspaces.valueList()) {
		auto count = counts.value(workspace);
		if (workspace->mWindowCount == count) continue;
		workspace->mWindowCount = count;
		emit workspace->changed();
	}

	if (focused != this->mFocusedWindow) {
		this->mFocusedWindow = focused;
		emit this->focusedWindowChanged();
	}
}

AeroSpaceQml::AeroSpaceQml() {
	auto* ipc = AeroSpaceIpc::instance();

	// clang-format off
	QObject::connect(ipc, &AeroSpaceIpc::rawEvent, this, &AeroSpaceQml::rawEvent);
	QObject::connect(ipc, &AeroSpaceIpc::availableChanged, this, &AeroSpaceQml::availableChanged);
	QObject::connect(ipc, &AeroSpaceIpc::focusedWorkspaceChanged, this, &AeroSpaceQml::focusedWorkspaceChanged);
	QObject::connect(ipc, &AeroSpaceIpc::focusedWindowChanged, this, &AeroSpaceQml::focusedWindowChanged);
	QObject::connect(ipc, &AeroSpaceIpc::focusedMonitorChanged, this, &AeroSpaceQml::focusedMonitorChanged);
	QObject::connect(ipc, &AeroSpaceIpc::modeChanged, this, &AeroSpaceQml::modeChanged);
	QObject::connect(ipc, &AeroSpaceIpc::pollIntervalChanged, this, &AeroSpaceQml::pollIntervalChanged);
	// clang-format on
}

void AeroSpaceQml::dispatch(const QString& command) {
	AeroSpaceIpc::instance()->dispatch(QProcess::splitCommand(command));
}

void AeroSpaceQml::dispatchArgs(const QStringList& arguments) {
	AeroSpaceIpc::instance()->dispatch(arguments);
}

void AeroSpaceQml::refresh() { AeroSpaceIpc::instance()->refresh(); }

AeroSpaceMonitor* AeroSpaceQml::monitorFor(QuickshellScreenInfo* screen) {
	if (screen == nullptr) return nullptr;

	// AeroSpace and Qt both use the display name macOS reports.
	for (auto* monitor: AeroSpaceIpc::instance()->monitors()->valueList()) {
		if (monitor->name() == screen->name()) return monitor;
	}

	return nullptr;
}

AeroSpaceWorkspace* AeroSpaceQml::findWorkspace(const QString& name) {
	return AeroSpaceIpc::instance()->findWorkspace(name);
}

bool AeroSpaceQml::available() { return AeroSpaceIpc::instance()->available(); }
UntypedObjectModel* AeroSpaceQml::workspaces() { return AeroSpaceIpc::instance()->workspaces(); }
UntypedObjectModel* AeroSpaceQml::windows() { return AeroSpaceIpc::instance()->windows(); }
UntypedObjectModel* AeroSpaceQml::monitors() { return AeroSpaceIpc::instance()->monitors(); }

AeroSpaceWorkspace* AeroSpaceQml::focusedWorkspace() {
	return AeroSpaceIpc::instance()->focusedWorkspace();
}

AeroSpaceWindow* AeroSpaceQml::focusedWindow() { return AeroSpaceIpc::instance()->focusedWindow(); }

AeroSpaceMonitor* AeroSpaceQml::focusedMonitor() {
	return AeroSpaceIpc::instance()->focusedMonitor();
}

QString AeroSpaceQml::mode() { return AeroSpaceIpc::instance()->mode(); }
qint32 AeroSpaceQml::pollInterval() { return AeroSpaceIpc::instance()->pollInterval(); }
void AeroSpaceQml::setPollInterval(qint32 interval) {
	AeroSpaceIpc::instance()->setPollInterval(interval);
}

} // namespace qs::aerospace
