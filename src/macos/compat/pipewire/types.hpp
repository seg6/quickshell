#pragma once

#include <qqmlintegration.h>
#include <qtmetamacros.h>

#include "../../audio/audio.hpp"

// The macOS audio types under the names the PipeWire service gives them, so
// they can be used as property types.

struct PwNodeCompat {
	Q_GADGET;
	QML_FOREIGN(qs::macos::audio::MacAudioNode);
	QML_NAMED_ELEMENT(PwNode);
	QML_UNCREATABLE("PwNodes cannot be created directly");
};

struct PwNodeAudioCompat {
	Q_GADGET;
	QML_FOREIGN(qs::macos::audio::MacAudioNodeAudio);
	QML_NAMED_ELEMENT(PwNodeAudio);
	QML_UNCREATABLE("PwNodeAudio cannot be created directly");
};
