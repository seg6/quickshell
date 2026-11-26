#include <qclipboard.h>
#include <qguiapplication.h>
#include <qlist.h>
#include <qqml.h>
#include <qstring.h>
#include <qtimer.h>

#include "../core/plugin.hpp"
#include "../windowmanager/windowmanager.hpp"
#include "cocoa.hpp"
#include "panel_window.hpp"
#include "spaces/spaces.hpp"

namespace {

class MacosPlugin: public QsEnginePlugin {
	QString name() override { return "macos"; }
	QList<QString> dependencies() override { return {"window"}; }

	bool applies() override { return QGuiApplication::platformName() == "cocoa"; }

	void init() override {
		qs::macos::makeAccessoryApp();

		// The fallback when no tiling window manager provides workspaces.
		qs::wm::WindowManager::setProvider([] {
			return qs::wm::spaces::SpacesWindowManager::instance();
		});

		// Qt only looks at the pasteboard when the application becomes active, which a
		// shell rarely does. There is no change notification, only a counter to poll.
		auto* timer = new QTimer(QGuiApplication::instance());
		timer->setInterval(500);

		QObject::connect(
		    timer,
		    &QTimer::timeout,
		    timer,
		    [count = qs::macos::pasteboardChangeCount()]() mutable {
			    auto current = qs::macos::pasteboardChangeCount();
			    if (current == count) return;
			    count = current;

			    // Passwords and one-time codes are not announced, so that clipboard
			    // histories built on the change signal never record them.
			    if (qs::macos::pasteboardIsPrivate()) return;

			    emit QGuiApplication::clipboard() -> changed(QClipboard::Clipboard);
		    }
		);

		timer->start();
	}

	void registerTypes() override {
		qmlRegisterType<MacPanelInterface>("Quickshell._MacosOverlay", 1, 0, "PanelWindow");

		qmlRegisterModuleImport(
		    "Quickshell",
		    QQmlModuleImportModuleAny,
		    "Quickshell._MacosOverlay",
		    QQmlModuleImportLatest
		);
	}
};

QS_REGISTER_PLUGIN(MacosPlugin);

} // namespace
