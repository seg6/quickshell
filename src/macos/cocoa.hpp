#pragma once

class QWindow;

namespace qs::macos {

// Runs as a menu-bar-less accessory app: no Dock icon, not managed by tiling WMs.
void makeAccessoryApp();

// Pins a window to every Space at desktop level (below) or above all windows.
void configurePanel(QWindow* window, bool aboveWindows, bool focusable);

} // namespace qs::macos
