#include "kiosk.hpp"

#include <qobject.h>
#include <qtmetamacros.h>

#include "../cocoa.hpp"

namespace qs::macos::lock {

MacKiosk::~MacKiosk() {
	if (this->mEnabled) qs::macos::setKioskMode(false);
}

void MacKiosk::setEnabled(bool enabled) {
	if (enabled == this->mEnabled) return;
	this->mEnabled = enabled;

	auto active = qs::macos::setKioskMode(enabled);
	if (active != this->mActive) {
		this->mActive = active;
		emit this->activeChanged();
	}

	emit this->enabledChanged();
}

} // namespace qs::macos::lock
