#pragma once

#include <qcontainerfwd.h>
#include <qhash.h>
#include <qobject.h>
#include <qproperty.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../core/doc.hpp"
#include "../../core/model.hpp"

namespace qs::macos::audio {

class MacAudioNode;

///! Volume and mute state of a @@MacAudioNode.
/// Mirrors @@Quickshell.Services.Pipewire.PwNodeAudio.
class MacAudioNodeAudio: public QObject {
	Q_OBJECT;
	// clang-format off
	/// If the device is currently muted. Setting this property changes the mute state.
	Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged);
	/// The volume of the device from 0 to 1. Setting this property changes the volume.
	Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacAudioNodeAudio objects are owned by MacAudioNode");

public:
	explicit MacAudioNodeAudio(MacAudioNode* node);

	[[nodiscard]] bool muted() const { return this->mMuted; }
	void setMuted(bool muted);

	[[nodiscard]] qreal volume() const { return this->mVolume; }
	void setVolume(qreal volume);

	void refresh();

signals:
	void mutedChanged();
	void volumeChanged();

private:
	MacAudioNode* node;
	bool mMuted = false;
	qreal mVolume = 0;
};

///! An audio device.
/// Mirrors the parts of @@Quickshell.Services.Pipewire.PwNode that apply to
/// CoreAudio devices.
class MacAudioNode: public QObject {
	Q_OBJECT;
	// clang-format off
	/// The CoreAudio device id.
	Q_PROPERTY(quint32 id READ id CONSTANT);
	/// The unique identifier of the device, stable across restarts.
	Q_PROPERTY(QString name READ name CONSTANT);
	/// The name of the device as shown to the user.
	Q_PROPERTY(QString description READ description CONSTANT);
	/// If the device plays audio rather than records it.
	Q_PROPERTY(bool isSink READ isSink CONSTANT);
	/// Volume and mute state of the device.
	Q_PROPERTY(qs::macos::audio::MacAudioNodeAudio* audio READ audio CONSTANT);
	/// Always true. Present for parity with PwNode.
	Q_PROPERTY(bool ready READ ready CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_UNCREATABLE("MacAudioNode objects are created by MacAudio");

public:
	explicit MacAudioNode(quint32 id, bool isSink, QObject* parent);
	~MacAudioNode() override;
	Q_DISABLE_COPY_MOVE(MacAudioNode);

	[[nodiscard]] quint32 id() const { return this->mId; }
	[[nodiscard]] QString name() const { return this->mName; }
	[[nodiscard]] QString description() const { return this->mDescription; }
	[[nodiscard]] bool isSink() const { return this->mIsSink; }
	[[nodiscard]] MacAudioNodeAudio* audio() { return &this->mAudio; }
	[[nodiscard]] bool ready() const { return true; } // NOLINT

private:
	quint32 mId;
	bool mIsSink;
	QString mName;
	QString mDescription;
	MacAudioNodeAudio mAudio;
};

///! Audio devices on macOS.
/// The counterpart of @@Quickshell.Services.Pipewire.Pipewire for CoreAudio.
/// macOS does not expose per-application streams, so only devices are listed.
class MacAudio: public QObject {
	Q_OBJECT;
	// clang-format off
	/// All audio devices. Devices that can both play and record appear twice.
	QSDOC_TYPE_OVERRIDE(ObjectModel<qs::macos::audio::MacAudioNode>*);
	Q_PROPERTY(UntypedObjectModel* nodes READ nodes CONSTANT);
	/// The default output device, or null. Setting this property changes the default.
	Q_PROPERTY(qs::macos::audio::MacAudioNode* defaultAudioSink READ defaultAudioSink WRITE setDefaultAudioSink NOTIFY defaultAudioSinkChanged);
	/// The default input device, or null. Setting this property changes the default.
	Q_PROPERTY(qs::macos::audio::MacAudioNode* defaultAudioSource READ defaultAudioSource WRITE setDefaultAudioSource NOTIFY defaultAudioSourceChanged);
	/// Always true. Present for parity with Pipewire.
	Q_PROPERTY(bool ready READ ready CONSTANT);
	// clang-format on
	QML_ELEMENT;
	QML_SINGLETON;

public:
	explicit MacAudio(QObject* parent = nullptr);
	~MacAudio() override;
	Q_DISABLE_COPY_MOVE(MacAudio);

	[[nodiscard]] UntypedObjectModel* nodes() { return &this->mNodes; }

	[[nodiscard]] MacAudioNode* defaultAudioSink() const { return this->mDefaultSink; }
	void setDefaultAudioSink(MacAudioNode* node);

	[[nodiscard]] MacAudioNode* defaultAudioSource() const { return this->mDefaultSource; }
	void setDefaultAudioSource(MacAudioNode* node);

	[[nodiscard]] bool ready() const { return true; } // NOLINT

signals:
	void defaultAudioSinkChanged();
	void defaultAudioSourceChanged();

public slots:
	void refreshDevices();
	void refreshDefaults();

private:
	[[nodiscard]] MacAudioNode* find(quint32 id, bool isSink) const;

	ObjectModel<MacAudioNode> mNodes {this};
	MacAudioNode* mDefaultSink = nullptr;
	MacAudioNode* mDefaultSource = nullptr;
};

} // namespace qs::macos::audio
