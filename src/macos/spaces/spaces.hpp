#pragma once

#include <qhash.h>
#include <qobject.h>
#include <qstring.h>
#include <qtimer.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../../windowmanager/windowmanager.hpp"
#include "../../windowmanager/windowset.hpp"

// Backs the generic WindowManager module with macOS's own spaces, for when no
// tiling window manager is running.
namespace qs::wm::spaces {

class SpacesWindowManager;

// A space, called a desktop in Mission Control.
class SpaceWindowset: public Windowset {
public:
	SpaceWindowset(SpacesWindowManager* manager, quint64 id);

	void activate() override;

	quint64 spaceId;
	// Position among the desktops of its display, starting at 1. Fullscreen
	// applications have a space but no number.
	qint32 number = 0;

	friend class SpacesWindowManager;
};

// A display, or all of them when displays do not have separate spaces.
class SpaceProjection: public WindowsetProjection {
public:
	explicit SpaceProjection(SpacesWindowManager* manager);

	friend class SpacesWindowManager;
};

class SpacesWindowManager: public WindowManager {
	Q_OBJECT;

public:
	static SpacesWindowManager* instance();

public slots:
	void sync();

private:
	SpacesWindowManager();

	QHash<quint64, SpaceWindowset*> windowsets;
	QHash<QString, SpaceProjection*> projections;
	QTimer pollTimer;
};

} // namespace qs::wm::spaces
