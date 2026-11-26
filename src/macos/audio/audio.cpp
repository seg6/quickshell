#include "audio.hpp"
#include <algorithm>
#include <vector>

#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <qlist.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <qobject.h>
#include <qstring.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/logcat.hpp"

namespace qs::macos::audio {

namespace {
QS_LOGGING_CATEGORY(logAudio, "quickshell.macos.audio", QtWarningMsg);

AudioObjectPropertyAddress address(AudioObjectPropertySelector selector, bool isSink) {
	return {
	    .mSelector = selector,
	    .mScope = isSink ? kAudioDevicePropertyScopeOutput : kAudioDevicePropertyScopeInput,
	    .mElement = kAudioObjectPropertyElementMain,
	};
}

AudioObjectPropertyAddress globalAddress(AudioObjectPropertySelector selector) {
	return {
	    .mSelector = selector,
	    .mScope = kAudioObjectPropertyScopeGlobal,
	    .mElement = kAudioObjectPropertyElementMain,
	};
}

QString stringProperty(AudioObjectID object, AudioObjectPropertySelector selector) {
	auto addr = globalAddress(selector);
	CFStringRef value = nullptr;
	UInt32 size = sizeof(value);

	if (AudioObjectGetPropertyData(object, &addr, 0, nullptr, &size, &value) != noErr || !value) {
		return QString();
	}

	auto string = QString::fromCFString(value);
	CFRelease(value);
	return string;
}

bool hasStreams(AudioObjectID device, bool isSink) {
	auto addr = address(kAudioDevicePropertyStreams, isSink);
	UInt32 size = 0;
	if (AudioObjectGetPropertyDataSize(device, &addr, 0, nullptr, &size) != noErr) return false;
	return size != 0;
}

std::vector<AudioObjectID> allDevices() {
	auto addr = globalAddress(kAudioHardwarePropertyDevices);
	UInt32 size = 0;

	if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &addr, 0, nullptr, &size) != noErr) {
		return {};
	}

	auto devices = std::vector<AudioObjectID>(size / sizeof(AudioObjectID));
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, &size, devices.data())
	    != noErr)
	{
		return {};
	}

	devices.resize(size / sizeof(AudioObjectID));
	return devices;
}

AudioObjectID defaultDevice(bool isSink) {
	auto addr = globalAddress(
	    isSink ? kAudioHardwarePropertyDefaultOutputDevice : kAudioHardwarePropertyDefaultInputDevice
	);

	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, &size, &device);
	return device;
}

// CoreAudio calls listeners on its own thread.
OSStatus onNodeChanged(
    AudioObjectID /*id*/,
    UInt32 /*count*/,
    const AudioObjectPropertyAddress* /*addrs*/,
    void* data
) {
	auto* audio = static_cast<MacAudioNodeAudio*>(data);
	QMetaObject::invokeMethod(audio, &MacAudioNodeAudio::refresh, Qt::QueuedConnection);
	return noErr;
}

OSStatus onDevicesChanged(
    AudioObjectID /*id*/,
    UInt32 /*count*/,
    const AudioObjectPropertyAddress* /*addrs*/,
    void* data
) {
	auto* audio = static_cast<MacAudio*>(data);
	QMetaObject::invokeMethod(audio, &MacAudio::refreshDevices, Qt::QueuedConnection);
	return noErr;
}

OSStatus onDefaultsChanged(
    AudioObjectID /*id*/,
    UInt32 /*count*/,
    const AudioObjectPropertyAddress* /*addrs*/,
    void* data
) {
	auto* audio = static_cast<MacAudio*>(data);
	QMetaObject::invokeMethod(audio, &MacAudio::refreshDefaults, Qt::QueuedConnection);
	return noErr;
}

// The volume of the device as a whole, which is what the system volume keys change.
constexpr AudioObjectPropertySelector VOLUME =
    kAudioHardwareServiceDeviceProperty_VirtualMainVolume;

} // namespace

MacAudioNodeAudio::MacAudioNodeAudio(MacAudioNode* node): QObject(node), node(node) {}

void MacAudioNodeAudio::refresh() {
	auto id = this->node->id();
	auto isSink = this->node->isSink();

	Float32 volume = 0;
	UInt32 size = sizeof(volume);
	auto volumeAddr = address(VOLUME, isSink);
	if (AudioObjectGetPropertyData(id, &volumeAddr, 0, nullptr, &size, &volume) == noErr) {
		// Compare as the device reports it, the conversion to qreal is not exact.
		if (static_cast<Float32>(this->mVolume) != volume) {
			this->mVolume = volume;
			emit this->volumeChanged();
		}
	}

	UInt32 muted = 0;
	size = sizeof(muted);
	auto muteAddr = address(kAudioDevicePropertyMute, isSink);
	if (AudioObjectGetPropertyData(id, &muteAddr, 0, nullptr, &size, &muted) == noErr) {
		if (this->mMuted != (muted != 0)) {
			this->mMuted = muted != 0;
			emit this->mutedChanged();
		}
	}
}

void MacAudioNodeAudio::setMuted(bool muted) {
	UInt32 value = muted ? 1 : 0;
	auto addr = address(kAudioDevicePropertyMute, this->node->isSink());

	if (AudioObjectSetPropertyData(this->node->id(), &addr, 0, nullptr, sizeof(value), &value)
	    != noErr)
	{
		qCWarning(logAudio) << "Could not change mute state of" << this->node->description();
	}
}

void MacAudioNodeAudio::setVolume(qreal volume) {
	auto value = static_cast<Float32>(std::clamp(volume, 0.0, 1.0));
	auto addr = address(VOLUME, this->node->isSink());

	if (AudioObjectSetPropertyData(this->node->id(), &addr, 0, nullptr, sizeof(value), &value)
	    != noErr)
	{
		qCWarning(logAudio) << "Could not change volume of" << this->node->description();
	}
}

MacAudioNode::MacAudioNode(quint32 id, bool isSink, QObject* parent)
    : QObject(parent)
    , mId(id)
    , mIsSink(isSink)
    , mName(stringProperty(id, kAudioDevicePropertyDeviceUID))
    , mDescription(stringProperty(id, kAudioObjectPropertyName))
    , mAudio(this) {
	auto volumeAddr = address(VOLUME, isSink);
	auto muteAddr = address(kAudioDevicePropertyMute, isSink);
	AudioObjectAddPropertyListener(id, &volumeAddr, &onNodeChanged, &this->mAudio);
	AudioObjectAddPropertyListener(id, &muteAddr, &onNodeChanged, &this->mAudio);

	this->mAudio.refresh();
}

MacAudioNode::~MacAudioNode() {
	auto volumeAddr = address(VOLUME, this->mIsSink);
	auto muteAddr = address(kAudioDevicePropertyMute, this->mIsSink);
	AudioObjectRemovePropertyListener(this->mId, &volumeAddr, &onNodeChanged, &this->mAudio);
	AudioObjectRemovePropertyListener(this->mId, &muteAddr, &onNodeChanged, &this->mAudio);
}

MacAudio::MacAudio(QObject* parent): QObject(parent) {
	auto devicesAddr = globalAddress(kAudioHardwarePropertyDevices);
	auto sinkAddr = globalAddress(kAudioHardwarePropertyDefaultOutputDevice);
	auto sourceAddr = globalAddress(kAudioHardwarePropertyDefaultInputDevice);

	// clang-format off
	AudioObjectAddPropertyListener(kAudioObjectSystemObject, &devicesAddr, &onDevicesChanged, this);
	AudioObjectAddPropertyListener(kAudioObjectSystemObject, &sinkAddr, &onDefaultsChanged, this);
	AudioObjectAddPropertyListener(kAudioObjectSystemObject, &sourceAddr, &onDefaultsChanged, this);
	// clang-format on

	this->refreshDevices();
}

MacAudio::~MacAudio() {
	auto devicesAddr = globalAddress(kAudioHardwarePropertyDevices);
	auto sinkAddr = globalAddress(kAudioHardwarePropertyDefaultOutputDevice);
	auto sourceAddr = globalAddress(kAudioHardwarePropertyDefaultInputDevice);

	// clang-format off
	AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &devicesAddr, &onDevicesChanged, this);
	AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &sinkAddr, &onDefaultsChanged, this);
	AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &sourceAddr, &onDefaultsChanged, this);
	// clang-format on
}

MacAudioNode* MacAudio::find(quint32 id, bool isSink) const {
	for (auto* node: this->mNodes.valueList()) {
		if (node->id() == id && node->isSink() == isSink) return node;
	}

	return nullptr;
}

void MacAudio::refreshDevices() {
	auto devices = allDevices();

	for (auto* node: this->mNodes.valueList()) {
		auto present = std::ranges::find(devices, node->id()) != devices.end();
		if (present && hasStreams(node->id(), node->isSink())) continue;

		// The defaults must not point at a node that is about to be deleted.
		if (node == this->mDefaultSink) {
			this->mDefaultSink = nullptr;
			emit this->defaultAudioSinkChanged();
		}

		if (node == this->mDefaultSource) {
			this->mDefaultSource = nullptr;
			emit this->defaultAudioSourceChanged();
		}

		this->mNodes.removeObject(node);
		node->deleteLater();
	}

	for (auto device: devices) {
		for (auto isSink: {true, false}) {
			if (!hasStreams(device, isSink) || this->find(device, isSink)) continue;
			this->mNodes.insertObject(new MacAudioNode(device, isSink, this));
		}
	}

	this->refreshDefaults();
}

void MacAudio::refreshDefaults() {
	auto* sink = this->find(defaultDevice(true), true);
	if (sink != this->mDefaultSink) {
		this->mDefaultSink = sink;
		emit this->defaultAudioSinkChanged();
	}

	auto* source = this->find(defaultDevice(false), false);
	if (source != this->mDefaultSource) {
		this->mDefaultSource = source;
		emit this->defaultAudioSourceChanged();
	}
}

void MacAudio::setDefaultAudioSink(MacAudioNode* node) {
	if (node == nullptr || !node->isSink()) return;

	AudioObjectID id = node->id();
	auto addr = globalAddress(kAudioHardwarePropertyDefaultOutputDevice);
	AudioObjectSetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, sizeof(id), &id);
}

void MacAudio::setDefaultAudioSource(MacAudioNode* node) {
	if (node == nullptr || node->isSink()) return;

	AudioObjectID id = node->id();
	auto addr = globalAddress(kAudioHardwarePropertyDefaultInputDevice);
	AudioObjectSetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, sizeof(id), &id);
}

} // namespace qs::macos::audio
