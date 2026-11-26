qt_add_library(quickshell-network STATIC
	network.cpp
	device.cpp
	wired.cpp
	wifi.cpp
	enums.cpp
	qml.cpp
)

target_include_directories(quickshell-network PRIVATE
	${CMAKE_CURRENT_BINARY_DIR}
)

qt_add_qml_module(quickshell-network
	URI Quickshell.Networking
	VERSION 0.1
	DEPENDENCIES QtQml
)

qs_add_module_deps_light(quickshell-network quickshell-core)
install_qml_module(quickshell-network)
target_link_libraries(quickshell-network PRIVATE Qt::Qml)

if (NETWORK_NM_effective)
	# For every target here and in nm, as they share the frontend headers.
	add_compile_definitions(QS_NETWORK_NM)
	add_subdirectory(nm)
	target_link_libraries(quickshell-network PRIVATE quickshell-network-nm Qt::DBus)
	qs_add_link_dependencies(quickshell-network quickshell-dbus)
	qs_module_pch(quickshell-network SET dbus)
else()
	# Stands in for the NetworkManager settings type that is part of the module's API.
	target_sources(quickshell-network PRIVATE settings_stub.hpp)
	qs_module_pch(quickshell-network)
endif()

if (APPLE)
	add_subdirectory(macos)
	target_compile_definitions(quickshell-network PRIVATE QS_NETWORK_MACOS)
	target_link_libraries(quickshell-network PRIVATE quickshell-network-macos)
endif()

target_link_libraries(quickshell PRIVATE quickshell-networkplugin)
