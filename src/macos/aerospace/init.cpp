#include <qcontainerfwd.h>
#include <qguiapplication.h>
#include <qlist.h>

#include "../../core/plugin.hpp"

namespace qs::wm::aerospace {
void installWmProvider();
}

namespace {

class AeroSpaceWmPlugin: public QsEnginePlugin {
	QList<QString> dependencies() override { return {"window"}; }

	bool applies() override { return QGuiApplication::platformName() == "cocoa"; }

	void init() override { qs::wm::aerospace::installWmProvider(); }
};

QS_REGISTER_PLUGIN(AeroSpaceWmPlugin);

} // namespace
