#pragma once

#include <qhash.h>
#include <qobject.h>
#include <qpointer.h>
#include <qtmetamacros.h>

#include "../../windowmanager/windowmanager.hpp"
#include "../../windowmanager/windowset.hpp"
#include "aerospace.hpp"

namespace qs::wm::aerospace {

class AeroWindowManager;

// An AeroSpace workspace.
class AeroWindowset: public Windowset {
public:
	AeroWindowset(AeroWindowManager* manager, qs::aerospace::AeroSpaceWorkspace* workspace);

	void sync(AeroWindowManager* manager);

	void activate() override;
	void setProjection(WindowsetProjection* projection) override;

	QPointer<qs::aerospace::AeroSpaceWorkspace> workspace;
};

// An AeroSpace monitor.
class AeroWindowsetProjection: public WindowsetProjection {
public:
	AeroWindowsetProjection(AeroWindowManager* manager, qs::aerospace::AeroSpaceMonitor* monitor);

	void sync();

	QPointer<qs::aerospace::AeroSpaceMonitor> monitor;
};

class AeroWindowManager: public WindowManager {
	Q_OBJECT;

public:
	static AeroWindowManager* instance();

	[[nodiscard]] AeroWindowsetProjection*
	projectionFor(qs::aerospace::AeroSpaceMonitor* monitor) const;

private slots:
	void sync();

private:
	AeroWindowManager();

	QHash<qs::aerospace::AeroSpaceWorkspace*, AeroWindowset*> windowsets;
	QHash<qs::aerospace::AeroSpaceMonitor*, AeroWindowsetProjection*> projections;
};

void installWmProvider();

} // namespace qs::wm::aerospace
