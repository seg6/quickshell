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

	this->pollTimer.setInterval(1000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &ToplevelManager::refresh);
	this->pollTimer.start();

	this->refresh();
}

void ToplevelManager::refresh() {
	auto windows = qs::macos::onScreenWindows();
	auto wanted = QList<Toplevel*>();
	Toplevel* active = nullptr;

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
	}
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

Toplevel* ToplevelManagerQml::activeToplevel() {
	return ToplevelManager::instance()->activeToplevel;
}

} // namespace qs::macos::toplevel
