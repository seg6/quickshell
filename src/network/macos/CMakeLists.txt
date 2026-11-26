qt_add_library(quickshell-network-macos STATIC
	backend.mm
)

# See src/macos/CMakeLists.txt.
set_source_files_properties(backend.mm PROPERTIES
	SKIP_PRECOMPILE_HEADERS ON
	COMPILE_OPTIONS -fobjc-arc
)

target_include_directories(quickshell-network-macos PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/..)

target_link_libraries(quickshell-network-macos PRIVATE
	Qt::Qml
	"-framework CoreLocation"
	"-framework CoreWLAN"
	"-framework SystemConfiguration"
)
