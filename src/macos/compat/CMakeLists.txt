# Modules under the names configurations written for Linux import, forwarding to
# their macOS counterparts, so such a configuration needs fewer changes to run.
# Each one also brings Quickshell.Macos into scope, where the types that already
# share a name with the Linux ones live (ToplevelManager, IdleInhibitor, ...).

set_source_files_properties(wayland/WlSessionLock.qml PROPERTIES QT_RESOURCE_ALIAS WlSessionLock.qml)
set_source_files_properties(wayland/WlSessionLockSurface.qml PROPERTIES QT_RESOURCE_ALIAS WlSessionLockSurface.qml)
qt_add_library(quickshell-macos-compat-wayland STATIC wayland/layershell.cpp)
qt_add_qml_module(quickshell-macos-compat-wayland
	URI Quickshell.Wayland
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	QML_FILES
		wayland/WlSessionLock.qml
		wayland/WlSessionLockSurface.qml
)
qs_add_module_deps_light(quickshell-macos-compat-wayland quickshell-core quickshell-window quickshell-macos)
target_include_directories(quickshell-macos-compat-wayland PRIVATE wayland)
target_link_libraries(quickshell-macos-compat-wayland PRIVATE Qt::Quick quickshell-macos)
qs_module_pch(quickshell-macos-compat-wayland)
install_qml_module(quickshell-macos-compat-wayland)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-waylandplugin)

set_source_files_properties(pipewire/Pipewire.qml PROPERTIES QT_RESOURCE_ALIAS Pipewire.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(pipewire/PwObjectTracker.qml PROPERTIES QT_RESOURCE_ALIAS PwObjectTracker.qml)
set_source_files_properties(pipewire/PwNodeLinkTracker.qml PROPERTIES QT_RESOURCE_ALIAS PwNodeLinkTracker.qml)
qt_add_qml_module(quickshell-macos-compat-pipewire
	STATIC
	URI Quickshell.Services.Pipewire
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	SOURCES pipewire/types.hpp
	QML_FILES
		pipewire/Pipewire.qml
		pipewire/PwObjectTracker.qml
		pipewire/PwNodeLinkTracker.qml
)
target_include_directories(quickshell-macos-compat-pipewire PRIVATE pipewire ../audio)
target_link_libraries(quickshell-macos-compat-pipewire PRIVATE Qt::Quick quickshell-macos)
install_qml_module(quickshell-macos-compat-pipewire)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-pipewireplugin)

set_source_files_properties(upower/UPower.qml PROPERTIES QT_RESOURCE_ALIAS UPower.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(upower/UPowerDeviceState.qml PROPERTIES QT_RESOURCE_ALIAS UPowerDeviceState.qml)
set_source_files_properties(upower/UPowerDeviceType.qml PROPERTIES QT_RESOURCE_ALIAS UPowerDeviceType.qml)
set_source_files_properties(upower/PowerProfile.qml PROPERTIES QT_RESOURCE_ALIAS PowerProfile.qml)
set_source_files_properties(upower/PowerProfiles.qml PROPERTIES QT_RESOURCE_ALIAS PowerProfiles.qml QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(quickshell-macos-compat-upower
	STATIC
	URI Quickshell.Services.UPower
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	QML_FILES
		upower/UPower.qml
		upower/UPowerDeviceState.qml
		upower/UPowerDeviceType.qml
		upower/PowerProfile.qml
		upower/PowerProfiles.qml
)
install_qml_module(quickshell-macos-compat-upower)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-upowerplugin)

set_source_files_properties(mpris/Mpris.qml PROPERTIES QT_RESOURCE_ALIAS Mpris.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(mpris/MprisPlaybackState.qml PROPERTIES QT_RESOURCE_ALIAS MprisPlaybackState.qml)
set_source_files_properties(mpris/MprisLoopState.qml PROPERTIES QT_RESOURCE_ALIAS MprisLoopState.qml)
qt_add_qml_module(quickshell-macos-compat-mpris
	STATIC
	URI Quickshell.Services.Mpris
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	QML_FILES
		mpris/Mpris.qml
		mpris/MprisPlaybackState.qml
		mpris/MprisLoopState.qml
)
install_qml_module(quickshell-macos-compat-mpris)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-mprisplugin)

set_source_files_properties(tray/SystemTray.qml PROPERTIES QT_RESOURCE_ALIAS SystemTray.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(tray/Status.qml PROPERTIES QT_RESOURCE_ALIAS Status.qml)
qt_add_qml_module(quickshell-macos-compat-tray
	STATIC
	URI Quickshell.Services.SystemTray
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	QML_FILES
		tray/SystemTray.qml
		tray/Status.qml
)
install_qml_module(quickshell-macos-compat-tray)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-trayplugin)

set_source_files_properties(notifications/NotificationServer.qml PROPERTIES QT_RESOURCE_ALIAS NotificationServer.qml)
set_source_files_properties(notifications/NotificationUrgency.qml PROPERTIES QT_RESOURCE_ALIAS NotificationUrgency.qml)
set_source_files_properties(notifications/NotificationCloseReason.qml PROPERTIES QT_RESOURCE_ALIAS NotificationCloseReason.qml)
qt_add_qml_module(quickshell-macos-compat-notifications
	STATIC
	URI Quickshell.Services.Notifications
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	QML_FILES
		notifications/NotificationServer.qml
		notifications/NotificationUrgency.qml
		notifications/NotificationCloseReason.qml
)
install_qml_module(quickshell-macos-compat-notifications)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-notificationsplugin)

set_source_files_properties(bluetooth/Bluetooth.qml PROPERTIES QT_RESOURCE_ALIAS Bluetooth.qml QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(bluetooth/BluetoothAdapter.qml PROPERTIES QT_RESOURCE_ALIAS BluetoothAdapter.qml)
set_source_files_properties(bluetooth/BluetoothDeviceState.qml PROPERTIES QT_RESOURCE_ALIAS BluetoothDeviceState.qml)
set_source_files_properties(bluetooth/BluetoothAdapterState.qml PROPERTIES QT_RESOURCE_ALIAS BluetoothAdapterState.qml)
qt_add_qml_module(quickshell-macos-compat-bluetooth
	STATIC
	URI Quickshell.Bluetooth
	VERSION 0.1
	IMPORTS Quickshell.Macos
	DEPENDENCIES QtQuick Quickshell
	SOURCES bluetooth/types.hpp
	QML_FILES
		bluetooth/Bluetooth.qml
		bluetooth/BluetoothAdapter.qml
		bluetooth/BluetoothDeviceState.qml
		bluetooth/BluetoothAdapterState.qml
)
target_include_directories(quickshell-macos-compat-bluetooth PRIVATE bluetooth ../bluetooth)
target_link_libraries(quickshell-macos-compat-bluetooth PRIVATE Qt::Quick quickshell-macos)
install_qml_module(quickshell-macos-compat-bluetooth)
target_link_libraries(quickshell PRIVATE quickshell-macos-compat-bluetoothplugin)

