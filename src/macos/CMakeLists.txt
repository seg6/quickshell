qt_add_library(quickshell-macos STATIC
	panel_window.cpp
	screen.cpp
	cocoa.mm
	audio/audio.cpp
	power/power.cpp
	idle/idle.cpp
	shortcuts/shortcut.cpp
)

set_source_files_properties(cocoa.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_AUTOMOC ON)

qt_add_qml_module(quickshell-macos
	URI Quickshell.Macos
	VERSION 0.1
	DEPENDENCIES QtQuick
)

qs_add_module_deps_light(quickshell-macos quickshell-core quickshell-window)

# The generated type registrations include headers by file name.
target_include_directories(quickshell-macos PRIVATE audio power idle shortcuts)

install_qml_module(quickshell-macos)

add_library(quickshell-macos-init OBJECT init.cpp)

target_link_libraries(quickshell-macos PRIVATE
	Qt::Quick
	"-framework AppKit"
	"-framework AudioToolbox"
	"-framework Carbon"
	"-framework CoreAudio"
	"-framework CoreGraphics"
	"-framework IOKit"
)
target_link_libraries(quickshell-macos-init PRIVATE Qt::Quick Qt::Qml)

qs_module_pch(quickshell-macos SET large)

target_link_libraries(quickshell PRIVATE quickshell-macosplugin quickshell-macos-init)

if (AEROSPACE_effective)
	add_subdirectory(aerospace)
endif()
