#pragma once

#include <qobject.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::macos::power {

///! Charge state of a @@MacPowerDevice.
/// Uses the same values as @@Quickshell.Services.UPower.UPowerDeviceState.
namespace MacPowerDeviceState { // NOLINT
Q_NAMESPACE;
QML_ELEMENT;

enum Enum : quint8 {
	Unknown = 0,
	Charging = 1,
	Discharging = 2,
	Empty = 3,
	FullyCharged = 4,
	/// Plugged in but not charging, for example while charging is paused to
	/// preserve the battery.
	PendingCharge = 5,
	PendingDischarge = 6,
};
Q_ENUM_NS(Enum);

} // namespace MacPowerDeviceState

///! The battery of the machine.
/// Mirrors the parts of @@Quickshell.Services.UPower.UPowerDevice macOS reports.
class MacPowerDevice: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the machine has a battery at all.
	Q_PROPERTY(bool isPresent READ isPresent NOTIFY changed);
	/// If the machine has a battery at all. Present for parity with UPowerDevice.
	Q_PROPERTY(bool isLaptopBattery READ isPresent NOTIFY changed);
	/// Charge from 0 to 1.
	Q_PROPERTY(qreal percentage READ percentage NOTIFY changed);
	/// Charge state of the battery.
	Q_PROPERTY(qs::macos::power::MacPowerDeviceState::Enum state READ state NOTIFY changed);
	/// Estimated seconds until empty, or 0 if not discharging or not yet known.
	Q_PROPERTY(qreal timeToEmpty READ timeToEmpty NOTIFY changed);
	/// Estimated seconds until fully charged, or 0 if not charging or not yet known.
	Q_PROPERTY(qreal timeToFull READ timeToFull NOTIFY changed);
	/// Battery health from 0 to 100, or 0 if unknown.
	Q_PROPERTY(qreal healthPercentage READ healthPercentage NOTIFY changed);
	/// Always true. Present for parity with UPowerDevice.
	Q_PROPERTY(bool ready READ ready CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacPowerDevice objects are owned by MacPower");

public:
	explicit MacPowerDevice(QObject* parent = nullptr): QObject(parent) {}

	[[nodiscard]] bool isPresent() const { return this->mPresent; }
	[[nodiscard]] qreal percentage() const { return this->mPercentage; }
	[[nodiscard]] MacPowerDeviceState::Enum state() const { return this->mState; }
	[[nodiscard]] qreal timeToEmpty() const { return this->mTimeToEmpty; }
	[[nodiscard]] qreal timeToFull() const { return this->mTimeToFull; }
	[[nodiscard]] qreal healthPercentage() const { return this->mHealth; }
	[[nodiscard]] bool ready() const { return true; } // NOLINT

signals:
	void changed();

private:
	bool mPresent = false;
	qreal mPercentage = 0;
	MacPowerDeviceState::Enum mState = MacPowerDeviceState::Unknown;
	qreal mTimeToEmpty = 0;
	qreal mTimeToFull = 0;
	qreal mHealth = 0;

	friend class MacPower;
};

///! Battery and power source information on macOS.
/// The counterpart of @@Quickshell.Services.UPower.UPower.
class MacPower: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The battery of the machine. Never null: check @@MacPowerDevice.isPresent.
	Q_PROPERTY(qs::macos::power::MacPowerDevice* displayDevice READ displayDevice CONSTANT);
	/// If the machine is currently running on battery power.
	Q_PROPERTY(bool onBattery READ onBattery NOTIFY onBatteryChanged);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacPower(QObject* parent = nullptr);
	~MacPower() override;
	Q_DISABLE_COPY_MOVE(MacPower);

	[[nodiscard]] MacPowerDevice* displayDevice() { return &this->mDevice; }
	[[nodiscard]] bool onBattery() const { return this->mOnBattery; }

	void refresh();

signals:
	void onBatteryChanged();

private:
	MacPowerDevice mDevice {this};
	bool mOnBattery = false;
	void* runLoopSource = nullptr;
};

} // namespace qs::macos::power
