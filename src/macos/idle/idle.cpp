#include "idle.hpp"
#include <algorithm>

#include <CoreGraphics/CoreGraphics.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <qobject.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::macos::idle {

IdleInhibitor::~IdleInhibitor() {
	if (this->assertion != 0) IOPMAssertionRelease(this->assertion);
}

void IdleInhibitor::setEnabled(bool enabled) {
	if (enabled == this->mEnabled) return;
	this->mEnabled = enabled;

	if (enabled) {
		IOPMAssertionID id = 0;
		auto result = IOPMAssertionCreateWithName(
		    kIOPMAssertionTypePreventUserIdleDisplaySleep,
		    kIOPMAssertionLevelOn,
		    CFSTR("Quickshell IdleInhibitor"),
		    &id
		);

		if (result == kIOReturnSuccess) this->assertion = id;
	} else if (this->assertion != 0) {
		IOPMAssertionRelease(this->assertion);
		this->assertion = 0;
	}

	emit this->enabledChanged();
}

void IdleInhibitor::setWindow(QObject* window) {
	if (window == this->mWindow) return;
	this->mWindow = window;
	emit this->windowChanged();
}

IdleMonitor::IdleMonitor(QObject* parent): QObject(parent) {
	this->timer.setSingleShot(true);
	QObject::connect(&this->timer, &QTimer::timeout, this, &IdleMonitor::check);
}

void IdleMonitor::setEnabled(bool enabled) {
	if (enabled == this->mEnabled) return;
	this->mEnabled = enabled;
	emit this->enabledChanged();
	this->check();
}

void IdleMonitor::setTimeout(qreal timeout) {
	if (timeout == this->mTimeout) return;
	this->mTimeout = timeout;
	emit this->timeoutChanged();
	this->check();
}

void IdleMonitor::setRespectInhibitors(bool respect) {
	if (respect == this->mRespectInhibitors) return;
	this->mRespectInhibitors = respect;
	emit this->respectInhibitorsChanged();
}

void IdleMonitor::setIdle(bool idle) {
	if (idle == this->mIsIdle) return;
	this->mIsIdle = idle;
	emit this->isIdleChanged();
}

void IdleMonitor::check() {
	this->timer.stop();

	if (!this->mEnabled || this->mTimeout <= 0) {
		this->setIdle(false);
		return;
	}

	// kCGAnyInputEventType
	auto idleFor = CGEventSourceSecondsSinceLastEventType(
	    kCGEventSourceStateCombinedSessionState,
	    static_cast<CGEventType>(~0U)
	);

	this->setIdle(idleFor >= this->mTimeout);

	// There is no notification for input, so wake when the timeout could next be
	// reached, and once idle poll for the user's return.
	auto wait = this->mIsIdle ? 1.0 : std::max(this->mTimeout - idleFor, 0.25);
	this->timer.start(static_cast<int>(wait * 1000));
}

} // namespace qs::macos::idle
