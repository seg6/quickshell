#define __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES 0
#include <CoreServices/CoreServices.h>

#include "desktopentry_macos.hpp"
#include <optional>

#include <qdir.h>
#include <qfileinfo.h>
#include <qregularexpression.h>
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

namespace {

struct SpotlightNames {
	QString name;
	QStringList alternateNames;
};

QString fromCF(CFTypeRef value) {
	if (!value || CFGetTypeID(value) != CFStringGetTypeID()) return {};
	return QString::fromCFString(static_cast<CFStringRef>(value));
}

std::optional<SpotlightNames> spotlight(const QString& path) {
	auto cfPath = path.toCFString();
	auto item = MDItemCreate(kCFAllocatorDefault, cfPath);
	CFRelease(cfPath);
	if (!item) return std::nullopt;

	auto names = SpotlightNames();

	if (auto display = MDItemCopyAttribute(item, kMDItemDisplayName)) {
		names.name = fromCF(display);
		if (names.name.endsWith(".app")) names.name.chop(4);
		CFRelease(display);
	}

	if (auto others = MDItemCopyAttribute(item, CFSTR("kMDItemAlternateNames"))) {
		if (CFGetTypeID(others) == CFArrayGetTypeID()) {
			auto array = static_cast<CFArrayRef>(others);
			for (CFIndex i = 0; i < CFArrayGetCount(array); i++) {
				auto other = fromCF(CFArrayGetValueAtIndex(array, i));
				if (!other.isEmpty()) names.alternateNames.append(other);
			}
		}
		CFRelease(others);
	}

	CFRelease(item);
	return names;
}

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

	auto addKeyword = [&data](QString word) {
		word = word.remove(QChar(0x200e)).remove(QChar(0x200f)).trimmed();
		if (word.endsWith(".app")) word.chop(4);
		static const auto placeholder = QRegularExpression("^[A-Z0-9]+(_[A-Z0-9]+)+$");
		if (word.isEmpty() || placeholder.match(word).hasMatch()) return;
		if (word.compare(data.name, Qt::CaseInsensitive) != 0
		    && !data.keywords.contains(word, Qt::CaseInsensitive))
			data.keywords.append(word);
	};

	if (auto metadata = spotlight(path)) {
		if (!metadata->name.isEmpty()) data.name = metadata->name;
		addKeyword(bundle.completeBaseName());
		for (const auto& other: metadata->alternateNames) addKeyword(other);
	}

	for (const auto* key: {"CFBundleDisplayName", "CFBundleName"}) {
		addKeyword(plist.value(key).toString());
	}

	// An agent (LSUIElement) has no Dock icon but is still opened by hand, like
	// Screenshot; only an application with no interface at all is left out.
	data.noDisplay = plist.value("LSBackgroundOnly").toBool();

	data.entries.insert("Type", "Application");
	data.entries.insert("Path", path);

	return data;
}

} // namespace qs::macos
