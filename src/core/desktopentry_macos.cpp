#include "desktopentry_macos.hpp"
#include <optional>

#include <qdir.h>
#include <qfileinfo.h>
#include <qsettings.h>
#include <qstring.h>
#include <qstringlist.h>

#include "desktopentry.hpp"

namespace qs::macos {

QStringList applicationDirs() {
	return {
	    "/System/Applications",
	    "/System/Applications/Utilities",
	    "/System/Library/CoreServices/Applications",
	    "/Applications",
	    "/Applications/Utilities",
	    QDir::homePath() + "/Applications",
	};
}

QStringList applicationBundles() { return {"/System/Library/CoreServices/Finder.app"}; }

std::optional<ParsedDesktopEntryData> parseAppBundle(const QFileInfo& bundle) {
	auto path = bundle.absoluteFilePath();
	auto plistPath = path + "/Contents/Info.plist";
	if (!QFileInfo::exists(plistPath)) return std::nullopt;

	// NativeFormat reads property lists on macOS, binary ones included.
	auto plist = QSettings(plistPath, QSettings::NativeFormat);

	auto data = ParsedDesktopEntryData();
	data.id = plist.value("CFBundleIdentifier").toString();
	if (data.id.isEmpty()) data.id = bundle.completeBaseName();

	// Finder shows the file name, which is also what users know an application by.
	// The names in Info.plist are frequently abbreviated or outdated.
	data.name = bundle.completeBaseName();
	data.startupClass = data.id;

	// The bundle is its own icon, see IconImageProvider.
	data.icon = path;

	data.command = {"/usr/bin/open", "-a", path};
	data.execString = "/usr/bin/open -a \"" + path + "\"";

	auto category = plist.value("LSApplicationCategoryType").toString();
	if (!category.isEmpty()) data.categories.append(category);

	// An agent (LSUIElement) has no Dock icon but is still opened by hand, like
	// Screenshot; only an application with no interface at all is left out.
	data.noDisplay = plist.value("LSBackgroundOnly").toBool();

	data.entries.insert("Type", "Application");
	data.entries.insert("Path", path);

	return data;
}

} // namespace qs::macos
