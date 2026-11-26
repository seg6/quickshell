qt_add_library(quickshell-aerospace STATIC
	aerospace.cpp
	windowmanager.cpp
)

qt_add_qml_module(quickshell-aerospace
	URI Quickshell.AeroSpace
	VERSION 0.1
	DEPENDENCIES QtQml
)

qs_add_module_deps_light(quickshell-aerospace quickshell-core)

install_qml_module(quickshell-aerospace)

target_link_libraries(quickshell-aerospace PRIVATE Qt::Quick quickshell-macos)

qs_module_pch(quickshell-aerospace SET large)

add_library(quickshell-aerospace-init OBJECT init.cpp)
target_link_libraries(quickshell-aerospace-init PRIVATE Qt::Quick)

target_link_libraries(quickshell PRIVATE quickshell-aerospaceplugin quickshell-aerospace-init)
