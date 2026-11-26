#include "power.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/ps/IOPowerSources.h>
#include <qobject.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::macos::power {

namespace {

void onPowerSourcesChanged(void* context) { static_cast<MacPower*>(context)->refresh(); }

qreal numberValue(CFDictionaryRef dict, const char* key, qreal fallback = 0) {
	auto cfKey = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
	const auto* value = static_cast<CFNumberRef>(CFDictionaryGetValue(dict, cfKey));
	CFRelease(cfKey);

	double number = fallback;
	if (value != nullptr && CFGetTypeID(value) == CFNumberGetTypeID()) {
		CFNumberGetValue(value, kCFNumberDoubleType, &number);
	}

	return number;
}

bool boolValue(CFDictionaryRef dict, const char* key) {
	auto cfKey = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
	const auto* value = static_cast<CFBooleanRef>(CFDictionaryGetValue(dict, cfKey));
	CFRelease(cfKey);

	return value != nullptr && CFGetTypeID(value) == CFBooleanGetTypeID() && CFBooleanGetValue(value);
}

QString stringValue(CFDictionaryRef dict, const char* key) {
	auto cfKey = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
	const auto* value = static_cast<CFStringRef>(CFDictionaryGetValue(dict, cfKey));
	CFRelease(cfKey);

	if (value == nullptr || CFGetTypeID(value) != CFStringGetTypeID()) return QString();
	return QString::fromCFString(value);
}

} // namespace

MacPower::MacPower(QObject* parent): QObject(parent) {
	auto* source = IOPSNotificationCreateRunLoopSource(&onPowerSourcesChanged, this);
	if (source != nullptr) {
		// Qt's event loop on macOS runs the main CFRunLoop.
		CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
		this->runLoopSource = source;
	}

	this->refresh();
}

MacPower::~MacPower() {
	if (this->runLoopSource != nullptr) {
		auto* source = static_cast<CFRunLoopSourceRef>(this->runLoopSource);
		CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
		CFRelease(source);
	}
}

void MacPower::refresh() {
	auto* blob = IOPSCopyPowerSourcesInfo();
	auto* sources = blob ? IOPSCopyPowerSourcesList(blob) : nullptr;

	auto present = false;
	qreal percentage = 0;
	auto state = MacPowerDeviceState::Unknown;
	qreal timeToEmpty = 0;
	qreal timeToFull = 0;
	qreal health = 0;
	auto onBattery = false;

	auto count = sources ? CFArrayGetCount(sources) : 0;
	for (CFIndex i = 0; i != count; ++i) {
		auto* description = IOPSGetPowerSourceDescription(blob, CFArrayGetValueAtIndex(sources, i));
		if (description == nullptr) continue;

		// External batteries, like those of a UPS, are not the machine's own.
		if (stringValue(description, kIOPSTypeKey) != kIOPSInternalBatteryType) continue;

		present = boolValue(description, kIOPSIsPresentKey);

		auto capacity = numberValue(description, kIOPSCurrentCapacityKey);
		auto maxCapacity = numberValue(description, kIOPSMaxCapacityKey, 100);
		percentage = maxCapacity > 0 ? capacity / maxCapacity : 0;

		auto charging = boolValue(description, kIOPSIsChargingKey);
		auto charged = boolValue(description, kIOPSIsChargedKey);
		onBattery = stringValue(description, kIOPSPowerSourceStateKey) == kIOPSBatteryPowerValue;

		if (onBattery)
			state = percentage <= 0 ? MacPowerDeviceState::Empty : MacPowerDeviceState::Discharging;
		else if (charged) state = MacPowerDeviceState::FullyCharged;
		else if (charging) state = MacPowerDeviceState::Charging;
		else state = MacPowerDeviceState::PendingCharge;

		// Minutes, or -1 while the system is still working out an estimate.
		auto minutesToEmpty = numberValue(description, kIOPSTimeToEmptyKey, -1);
		auto minutesToFull = numberValue(description, kIOPSTimeToFullChargeKey, -1);
		if (onBattery && minutesToEmpty > 0) timeToEmpty = minutesToEmpty * 60;
		if (charging && minutesToFull > 0) timeToFull = minutesToFull * 60;

		auto condition = stringValue(description, kIOPSBatteryHealthKey);
		if (condition == kIOPSGoodValue) health = 100;
		else if (condition == kIOPSFairValue) health = 60;
		else if (condition == kIOPSPoorValue) health = 30;

		break;
	}

	if (sources) CFRelease(sources);
	if (blob) CFRelease(blob);

	auto& device = this->mDevice;
	auto deviceChanged = device.mPresent != present || device.mPercentage != percentage
	                  || device.mState != state || device.mTimeToEmpty != timeToEmpty
	                  || device.mTimeToFull != timeToFull || device.mHealth != health;

	device.mPresent = present;
	device.mPercentage = percentage;
	device.mState = state;
	device.mTimeToEmpty = timeToEmpty;
	device.mTimeToFull = timeToFull;
	device.mHealth = health;

	if (deviceChanged) emit device.changed();

	if (this->mOnBattery != onBattery) {
		this->mOnBattery = onBattery;
		emit this->onBatteryChanged();
	}
}

} // namespace qs::macos::power
