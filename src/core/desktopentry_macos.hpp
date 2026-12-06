#pragma once

#include <optional>

#include <qfileinfo.h>
#include <qstringlist.h>

#include "desktopentry.hpp"

namespace qs::macos {

// Directories searched for application bundles.
QStringList applicationDirs();

// Applications kept in folders that are not searched as a whole, because those
// hold the system's own helpers too.
QStringList applicationBundles();

// Describes an application bundle in the terms of a desktop entry, so launchers
// written against DesktopEntries work with macOS applications.
std::optional<ParsedDesktopEntryData> parseAppBundle(const QFileInfo& bundle);

} // namespace qs::macos
