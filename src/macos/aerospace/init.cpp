#include <qcontainerfwd.h>
#include <qguiapplication.h>
#include <qlist.h>

#include "../../core/plugin.hpp"

namespace qs::wm::aerospace {
void installWmProvider();
}

namespace {

class AeroSpaceWmPlugin: public QsEnginePlugin {
	// After the macos plugin, whose provider this one replaces.
	QList<QString> dependencies() override { return {"window", "macos"}; }

	bool applies() override { return QGuiApplication::platformName() == "cocoa"; }

	void init() override { qs::wm::aerospace::installWmProvider(); }
};

QS_REGISTER_PLUGIN(AeroSpaceWmPlugin);

} // namespace
