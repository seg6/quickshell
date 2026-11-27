qt_add_library(quickshell-macos STATIC
	panel_window.cpp
	screen.cpp
	cocoa.mm
	audio/audio.cpp
	power/power.cpp
	idle/idle.cpp
	shortcuts/shortcut.cpp
	media/media.mm
	lock/kiosk.cpp
	spaces/spaces.cpp
	toplevel/toplevel.cpp
	bluetooth/bluetooth.mm
	blur/blur.cpp
	tray/tray.mm
	screencopy/view.cpp
	permissions/permissions.mm
	notifications/notifications.mm
)

# Objective-C++ sources use automatic reference counting, so objects kept in
# variables stay alive without manual retain and release calls.
set_source_files_properties(cocoa.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_AUTOMOC ON COMPILE_OPTIONS -fobjc-arc)
set_source_files_properties(media/media.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
set_source_files_properties(bluetooth/bluetooth.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
set_source_files_properties(tray/tray.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
set_source_files_properties(permissions/permissions.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)
set_source_files_properties(notifications/notifications.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON COMPILE_OPTIONS -fobjc-arc)

set_source_files_properties(lock/MacSessionLock.qml PROPERTIES QT_RESOURCE_ALIAS MacSessionLock.qml)
set_source_files_properties(lock/MacSessionLockSurface.qml PROPERTIES QT_RESOURCE_ALIAS MacSessionLockSurface.qml)

qt_add_qml_module(quickshell-macos
	URI Quickshell.Macos
	VERSION 0.1
	DEPENDENCIES QtQuick
	QML_FILES
		lock/MacSessionLock.qml
		lock/MacSessionLockSurface.qml
)

qs_add_module_deps_light(quickshell-macos quickshell-core quickshell-window)

# The generated type registrations include headers by file name.
target_include_directories(quickshell-macos PRIVATE audio power idle shortcuts media lock toplevel bluetooth blur tray screencopy permissions notifications)

install_qml_module(quickshell-macos)

add_library(quickshell-macos-init OBJECT init.cpp)

target_link_libraries(quickshell-macos PRIVATE
	Qt::Quick
	# QWindowSystemInterface, for handing Qt the pointer events it drops.
	Qt::GuiPrivate
	"-framework AppKit"
	"-framework ApplicationServices"
	"-framework AudioToolbox"
	"-framework Carbon"
	"-framework CoreAudio"
	"-framework CoreGraphics"
	"-framework CoreLocation"
	"-framework IOBluetooth"
	"-framework IOKit"
	"-framework QuartzCore"
	"-framework ScreenCaptureKit"
	sqlite3
)
target_link_libraries(quickshell-macos-init PRIVATE Qt::Quick Qt::Qml)

qs_module_pch(quickshell-macos SET large)

target_link_libraries(quickshell PRIVATE quickshell-macosplugin quickshell-macos-init)

add_subdirectory(compat)

if (AEROSPACE_effective)
	add_subdirectory(aerospace)
endif()
