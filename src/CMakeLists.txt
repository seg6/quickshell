qt_add_executable(quickshell main.cpp)

if (MACOS_BUNDLE_effective)
	set_target_properties(quickshell PROPERTIES
		MACOSX_BUNDLE TRUE
		OUTPUT_NAME Quickshell
		MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/assets/Info.plist.in
	)

	add_custom_command(TARGET quickshell POST_BUILD
		COMMAND codesign --force --sign "${MACOS_SIGN_IDENTITY}" $<TARGET_BUNDLE_DIR:quickshell>
		COMMENT "Signing Quickshell.app"
		VERBATIM
	)

	if ("${MACOS_BUNDLE_DIR}" STREQUAL "")
		set(MACOS_BUNDLE_DIR "${CMAKE_INSTALL_PREFIX}/Applications")
	endif()

	install(TARGETS quickshell BUNDLE DESTINATION ${MACOS_BUNDLE_DIR})

	# Keep the command line entry points next to other tools.
	install(CODE "
		file(MAKE_DIRECTORY \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}\")
		execute_process(
			COMMAND ${CMAKE_COMMAND} -E create_symlink \
			${MACOS_BUNDLE_DIR}/Quickshell.app/Contents/MacOS/Quickshell \
			\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}/quickshell
		)
	")
else()
	install(TARGETS quickshell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

add_subdirectory(build)
add_subdirectory(launch)
add_subdirectory(core)
add_subdirectory(debug)
add_subdirectory(ipc)
add_subdirectory(window)
add_subdirectory(io)
add_subdirectory(widgets)
add_subdirectory(ui)
add_subdirectory(windowmanager)

if (CRASH_HANDLER)
	add_subdirectory(crash)
endif()

if (DBUS)
	add_subdirectory(dbus)
endif()

if (WAYLAND)
	add_subdirectory(wayland)
endif()

if (X11)
	add_subdirectory(x11)
endif()

if (MACOS)
	add_subdirectory(macos)
endif()

if (I3)
	add_subdirectory(x11/i3)
endif()

add_subdirectory(services)

if (BLUETOOTH)
	add_subdirectory(bluetooth)
endif()

if (NETWORK)
	add_subdirectory(network)
endif()
