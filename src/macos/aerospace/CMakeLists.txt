qt_add_library(quickshell-aerospace STATIC
	aerospace.cpp
)

qt_add_qml_module(quickshell-aerospace
	URI Quickshell.AeroSpace
	VERSION 0.1
	DEPENDENCIES QtQml
)

qs_add_module_deps_light(quickshell-aerospace quickshell-core)

install_qml_module(quickshell-aerospace)

target_link_libraries(quickshell-aerospace PRIVATE Qt::Quick)

qs_module_pch(quickshell-aerospace SET large)

target_link_libraries(quickshell PRIVATE quickshell-aerospaceplugin)
