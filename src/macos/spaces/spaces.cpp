#include "spaces.hpp"

#include <qguiapplication.h>
#include <qlist.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qproperty.h>
#include <qscreen.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtypes.h>

#include "../../core/logcat.hpp"
#include "../../windowmanager/windowmanager.hpp"
#include "../../windowmanager/windowset.hpp"
#include "../cocoa.hpp"

namespace qs::wm::spaces {

namespace {
QS_LOGGING_CATEGORY(logSpaces, "quickshell.macos.spaces", QtWarningMsg);
}

SpaceWindowset::SpaceWindowset(SpacesWindowManager* manager, quint64 id)
    : Windowset(manager)
    , spaceId(id) {
	this->bId = QString::number(id);
}

void SpaceWindowset::activate() {
	if (this->number == 0) {
		qCWarning(logSpaces) << "Fullscreen spaces cannot be switched to.";
		return;
	}

	// macOS has no supported call for this, so the system shortcut is pressed.
	if (!qs::macos::pressSwitchToDesktop(this->number)) {
		qCWarning(logSpaces) << "Switching spaces needs the Accessibility permission, the "
		                        "\"Switch to Desktop\" shortcuts turned on, and a desktop number "
		                        "from 1 to 9.";
	}
}

SpaceProjection::SpaceProjection(SpacesWindowManager* manager): WindowsetProjection(manager) {}

SpacesWindowManager* SpacesWindowManager::instance() {
	static auto* instance = new SpacesWindowManager(); // NOLINT
	return instance;
}

SpacesWindowManager::SpacesWindowManager() {
	qs::macos::onActiveSpaceChanged([this] { this->sync(); });

	// clang-format off
	QObject::connect(qGuiApp, &QGuiApplication::screenAdded, this, &SpacesWindowManager::sync);
	QObject::connect(qGuiApp, &QGuiApplication::screenRemoved, this, &SpacesWindowManager::sync);
	// clang-format on

	// Adding or removing a space sends no notification.
	this->pollTimer.setInterval(3000);
	QObject::connect(&this->pollTimer, &QTimer::timeout, this, &SpacesWindowManager::sync);
	this->pollTimer.start();

	// Projections look up the WindowManager when created, and this constructor
	// runs while that lookup is being initialized, so the first sync has to wait.
	QMetaObject::invokeMethod(this, &SpacesWindowManager::sync, Qt::QueuedConnection);
}

void SpacesWindowManager::sync() {
	auto displays = qs::macos::managedSpaces();
	auto canSwitch = qs::macos::isAccessibilityTrusted();

	Qt::beginPropertyUpdateGroup();

	auto projectionList = QList<WindowsetProjection*>();
	auto windowsetList = QList<Windowset*>();

	for (const auto& display: displays) {
		auto*& projection = this->projections[display.screenName];
		if (projection == nullptr) projection = new SpaceProjection(this);

		auto screens = QList<QScreen*>();
		for (auto* screen: QGuiApplication::screens()) {
			if (screen->name() == display.screenName) screens.append(screen);
		}

		projection->bQScreens = screens;
		projectionList.append(projection);

		qint32 number = 0;
		for (const auto& space: display.spaces) {
			auto*& windowset = this->windowsets[space.id];
			if (windowset == nullptr) windowset = new SpaceWindowset(this, space.id);

			if (!space.fullscreen) number++;
			windowset->number = space.fullscreen ? 0 : number;

			windowset->bName = space.fullscreen ? QStringLiteral("fullscreen") : QString::number(number);
			windowset->bCoordinates = QList<qint32> {number};
			windowset->bActive = space.current;
			windowset->bShouldDisplay = true;
			windowset->bCanActivate = canSwitch && !space.fullscreen && number <= 9;
			windowset->bProjection = projection;
			windowsetList.append(windowset);
		}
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

} // namespace qs::wm::spaces
