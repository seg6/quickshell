#include "toplevel.hpp"
#include <algorithm>

#include <qguiapplication.h>
#include <qlist.h>
#include <qobject.h>
#include <qscreen.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtypes.h>

#include "../../core/model.hpp"
#include "../../core/qmlglobal.hpp"
#include "../../core/qmlscreen.hpp"
#include "../cocoa.hpp"

namespace qs::macos::toplevel {

namespace {
// macOS does not say when another application's window moves, so they are
// looked at again and again: at a walking pace while nothing happens, and
// every frame for a moment after something did, which is when a window is
// being dragged, resized or rearranged and whatever follows it should keep up.
constexpr int SLOW = 250;
constexpr int FAST = 8;
constexpr int FAST_FOR = 600;
} // namespace

void Toplevel::activate() { qs::macos::activateApp(this->pid); }

QList<QuickshellScreenInfo*> Toplevel::screens() const {
	auto screens = QList<QuickshellScreenInfo*>();

	for (auto* screen: QGuiApplication::screens()) {
		if (!screen->geometry().intersects(this->mGeometry)) continue;
		if (auto* info = QuickshellTracked::instance()->screenInfo(screen)) screens.append(info);
	}

	return screens;
}

ToplevelManager* ToplevelManager::instance() {
	static auto* instance = new ToplevelManager(); // NOLINT
	return instance;
}

ToplevelManager::ToplevelManager() {
	qs::macos::onActiveAppChanged([this] { this->refresh(); });

	this->pollTimer.setInterval(SLOW);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &ToplevelManager::refresh);
	this->pollTimer.start();

	this->refresh();
}

void ToplevelManager::expectChange() {
	this->pace(true);
	this->refresh();
}

void ToplevelManager::pace(bool changed) {
	if (changed) this->sinceChange.start();
	auto fast = this->sinceChange.isValid() && this->sinceChange.elapsed() < FAST_FOR;
	auto interval = fast ? FAST : SLOW;
	if (this->pollTimer.interval() != interval) this->pollTimer.setInterval(interval);
}

void ToplevelManager::refresh() {
	auto windows = qs::macos::onScreenWindows();
	auto wanted = QList<Toplevel*>();
	Toplevel* active = nullptr;
	auto changed = false;

	for (const auto& window: windows) {
		const auto& list = this->toplevels.valueList();
		auto it = std::ranges::find_if(list, [&](Toplevel* t) { return t->id == window.id; });

		auto* toplevel = it != list.end()
		                   ? *it
		                   : new Toplevel(window.id, window.pid, window.appId, window.appName, this);

		if (toplevel->mTitle != window.title) {
			toplevel->mTitle = window.title;
			emit toplevel->titleChanged();
		}

		if (toplevel->mGeometry != window.geometry) {
			toplevel->mGeometry = window.geometry;
			emit toplevel->geometryChanged();
			changed = true;
		}

		// Windows come front to back, so the first of the active application is in front.
		auto activated = window.appActive && active == nullptr;
		if (activated) active = toplevel;

		if (toplevel->mActivated != activated) {
			toplevel->mActivated = activated;
			emit toplevel->activatedChanged();
		}

		wanted.append(toplevel);
	}

	for (auto* toplevel: QList<Toplevel*>(this->toplevels.valueList())) {
		if (wanted.contains(toplevel)) continue;
		this->toplevels.removeObject(toplevel);
		toplevel->deleteLater();
	}

	for (qsizetype i = 0; i != wanted.size(); ++i) {
		auto* toplevel = wanted.at(i);
		auto current = this->toplevels.valueList().indexOf(toplevel);
		if (current == i) continue;
		if (current != -1) this->toplevels.removeObject(toplevel);
		this->toplevels.insertObject(toplevel, i);
	}

	if (active != this->activeToplevel) {
		this->activeToplevel = active;
		emit this->activeToplevelChanged();
		changed = true;
	}

	this->pace(changed);
}

ToplevelManagerQml::ToplevelManagerQml(QObject* parent): QObject(parent) {
	QObject::connect(
	    ToplevelManager::instance(),
	    &ToplevelManager::activeToplevelChanged,
	    this,
	    &ToplevelManagerQml::activeToplevelChanged
	);
}

UntypedObjectModel* ToplevelManagerQml::toplevels() {
	return &ToplevelManager::instance()->toplevels;
}

void ToplevelManagerQml::expectChange() { ToplevelManager::instance()->expectChange(); }

Toplevel* ToplevelManagerQml::activeToplevel() {
	return ToplevelManager::instance()->activeToplevel;
}

} // namespace qs::macos::toplevel
