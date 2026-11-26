#include "windowmanager.hpp"

#include <qguiapplication.h>
#include <qlist.h>
#include <qlogging.h>
#include <qobject.h>
#include <qproperty.h>
#include <qscreen.h>
#include <qstring.h>
#include <qtenvironmentvariables.h>

#include "../../windowmanager/screenprojection.hpp"
#include "../../windowmanager/windowmanager.hpp"
#include "../../windowmanager/windowset.hpp"
#include "../cocoa.hpp"
#include "../spaces/spaces.hpp"
#include "aerospace.hpp"

namespace qs::wm::aerospace {

using qs::aerospace::AeroSpaceIpc;
using qs::aerospace::AeroSpaceMonitor;
using qs::aerospace::AeroSpaceWorkspace;

AeroWindowset::AeroWindowset(AeroWindowManager* manager, AeroSpaceWorkspace* workspace)
    : Windowset(manager)
    , workspace(workspace) {
	this->sync(manager);
}

void AeroWindowset::sync(AeroWindowManager* manager) {
	if (this->workspace == nullptr) return;

	Qt::beginPropertyUpdateGroup();
	this->bId = this->workspace->name();
	this->bName = this->workspace->name();
	this->bActive = this->workspace->active();
	this->bShouldDisplay = true;
	this->bCanActivate = true;
	this->bCanSetProjection = true;
	this->bProjection = manager->projectionFor(this->workspace->monitor());
	Qt::endPropertyUpdateGroup();
}

void AeroWindowset::activate() {
	if (this->workspace != nullptr) this->workspace->activate();
}

void AeroWindowset::setProjection(WindowsetProjection* projection) {
	if (this->workspace == nullptr) return;

	AeroSpaceMonitor* monitor = nullptr;

	if (auto* p = dynamic_cast<AeroWindowsetProjection*>(projection)) {
		monitor = p->monitor;
	} else if (auto* p = dynamic_cast<ScreenProjection*>(projection)) {
		// AeroSpace and Qt both use the display name macOS reports.
		for (auto* candidate: AeroSpaceIpc::instance()->monitors()->valueList()) {
			if (p->screen() != nullptr && candidate->name() == p->screen()->name()) {
				monitor = candidate;
			}
		}
	}

	if (monitor == nullptr) {
		qCritical() << "Cannot set a windowset's projection to" << projection
		            << "as no AeroSpace monitor could be derived.";
		return;
	}

	AeroSpaceIpc::instance()->dispatch(
	    {"move-workspace-to-monitor",
			 "--workspace",
			 this->workspace->name(),
			 QString::number(monitor->id())}
	);
}

AeroWindowsetProjection::AeroWindowsetProjection(
    AeroWindowManager* manager,
    AeroSpaceMonitor* monitor
)
    : WindowsetProjection(manager)
    , monitor(monitor) {
	this->sync();
}

void AeroWindowsetProjection::sync() {
	auto screens = QList<QScreen*>();

	if (this->monitor != nullptr) {
		for (auto* screen: QGuiApplication::screens()) {
			if (screen->name() == this->monitor->name()) screens.append(screen);
		}
	}

	this->bQScreens = screens;
}

AeroWindowManager* AeroWindowManager::instance() {
	static auto* instance = new AeroWindowManager(); // NOLINT
	return instance;
}

AeroWindowManager::AeroWindowManager() {
	QObject::connect(
	    AeroSpaceIpc::instance(),
	    &AeroSpaceIpc::stateChanged,
	    this,
	    &AeroWindowManager::sync
	);

	// Projections look up the WindowManager when created, and this constructor
	// runs while that lookup is being initialized, so the first sync has to wait.
	QMetaObject::invokeMethod(this, &AeroWindowManager::sync, Qt::QueuedConnection);
}

AeroWindowsetProjection* AeroWindowManager::projectionFor(AeroSpaceMonitor* monitor) const {
	return this->projections.value(monitor);
}

void AeroWindowManager::sync() {
	auto* ipc = AeroSpaceIpc::instance();

	// Projections are created before and destroyed after windowsets, so no
	// windowset ever points at a projection that is gone.
	Qt::beginPropertyUpdateGroup();

	auto projectionList = QList<WindowsetProjection*>();
	for (auto* monitor: ipc->monitors()->valueList()) {
		auto*& projection = this->projections[monitor];
		if (projection == nullptr) projection = new AeroWindowsetProjection(this, monitor);
		else projection->sync();
		projectionList.append(projection);
	}

	auto windowsetList = QList<Windowset*>();
	for (auto* workspace: ipc->workspaces()->valueList()) {
		auto*& windowset = this->windowsets[workspace];
		if (windowset == nullptr) windowset = new AeroWindowset(this, workspace);
		else windowset->sync(this);
		windowsetList.append(windowset);
	}

	this->bWindowsets = windowsetList;
	this->bWindowsetProjections = projectionList;

	Qt::endPropertyUpdateGroup();

	for (auto it = this->windowsets.begin(); it != this->windowsets.end();) {
		if (windowsetList.contains(it.value())) {
			++it;
		} else {
			it.value()->deleteLater();
			it = this->windowsets.erase(it);
		}
	}

	for (auto it = this->projections.begin(); it != this->projections.end();) {
		if (projectionList.contains(it.value())) {
			++it;
		} else {
			it.value()->deleteLater();
			it = this->projections.erase(it);
		}
	}
}

void installWmProvider() {
	WindowManager::setProvider([]() -> WindowManager* {
		// Decided when the module is first used: AeroSpace's workspaces when it is
		// running, macOS's own spaces otherwise.
		// QS_DISABLE_AEROSPACE forces the latter.
		if (qEnvironmentVariableIsEmpty("QS_DISABLE_AEROSPACE")
		    && qs::macos::isAppRunning("bobko.aerospace"))
		{
			return AeroWindowManager::instance();
		}

		return qs::wm::spaces::SpacesWindowManager::instance();
	});
}

} // namespace qs::wm::aerospace
