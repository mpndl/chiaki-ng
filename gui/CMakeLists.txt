
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(APPLE)
	enable_language(OBJCXX)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Concurrent Svg Qml Quick Widgets)
if(Qt6_VERSION VERSION_GREATER_EQUAL "6.10.0")
	find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()

find_package(Qt6 COMPONENTS WebEngineQuick)
find_package(Qt6 COMPONENTS DBus)

if(WIN32)
	add_definitions(-DWIN32_LEAN_AND_MEAN)
endif()

set(SOURCE_FILES
	include/exception.h
	src/main.cpp
	include/discoverymanager.h
	src/discoverymanager.cpp
	include/streamsession.h
	src/streamsession.cpp
	include/sessionlog.h
	src/sessionlog.cpp
	include/settings.h
	src/settings.cpp
	include/host.h
	src/host.cpp
	res/resources.qrc
	include/controllermanager.h
	src/controllermanager.cpp
	include/psnaccountid.h
	src/psnaccountid.cpp
	include/psntoken.h
	src/psntoken.cpp
	include/jsonrequester.h
	src/jsonrequester.cpp
	src/qml/qml.qrc
	include/qmlmainwindow.h
	src/qmlmainwindow.cpp
	include/qmlbackend.h
	src/qmlbackend.cpp
	include/qmlcontroller.h
	src/qmlcontroller.cpp
	include/qmlsettings.h
	src/qmlsettings.cpp
	include/qmlsvgprovider.h
	src/qmlsvgprovider.cpp
	include/systemdinhibit.h
	src/systemdinhibit.cpp
	include/waylandmousecapture.h
	src/waylandmousecapture.cpp
	)
set(RESOURCE_FILES "")

set(CHIAKI_HAVE_WAYLAND_POINTER_LOCK OFF)
set(CHIAKI_WAYLAND_GENERATED_DIR "")
if(UNIX AND NOT APPLE)
	find_package(Qt6 QUIET COMPONENTS WaylandClient)
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
		pkg_check_modules(WAYLAND_PROTOCOLS QUIET wayland-protocols)
	endif()
	find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
	if(TARGET Qt6::WaylandClient AND WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER_EXECUTABLE)
		if(WAYLAND_PROTOCOLS_FOUND)
			pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
		endif()
		if(NOT WAYLAND_PROTOCOLS_DIR)
			set(WAYLAND_PROTOCOLS_DIR "/usr/share/wayland-protocols")
		endif()
		set(WAYLAND_POINTER_CONSTRAINTS_XML
			"${WAYLAND_PROTOCOLS_DIR}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml")
		set(WAYLAND_RELATIVE_POINTER_XML
			"${WAYLAND_PROTOCOLS_DIR}/unstable/relative-pointer/relative-pointer-unstable-v1.xml")
		if(EXISTS "${WAYLAND_POINTER_CONSTRAINTS_XML}" AND EXISTS "${WAYLAND_RELATIVE_POINTER_XML}")
			set(CHIAKI_HAVE_WAYLAND_POINTER_LOCK ON)
			set(CHIAKI_WAYLAND_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated-wayland-protocols")
			set(WAYLAND_POINTER_CONSTRAINTS_HEADER
				"${CHIAKI_WAYLAND_GENERATED_DIR}/pointer-constraints-unstable-v1-client-protocol.h")
			set(WAYLAND_POINTER_CONSTRAINTS_SOURCE
				"${CHIAKI_WAYLAND_GENERATED_DIR}/pointer-constraints-unstable-v1-protocol.c")
			set(WAYLAND_RELATIVE_POINTER_HEADER
				"${CHIAKI_WAYLAND_GENERATED_DIR}/relative-pointer-unstable-v1-client-protocol.h")
			set(WAYLAND_RELATIVE_POINTER_SOURCE
				"${CHIAKI_WAYLAND_GENERATED_DIR}/relative-pointer-unstable-v1-protocol.c")
			add_custom_command(
				OUTPUT "${WAYLAND_POINTER_CONSTRAINTS_HEADER}" "${WAYLAND_POINTER_CONSTRAINTS_SOURCE}"
				COMMAND "${CMAKE_COMMAND}" -E make_directory "${CHIAKI_WAYLAND_GENERATED_DIR}"
				COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header
					"${WAYLAND_POINTER_CONSTRAINTS_XML}" "${WAYLAND_POINTER_CONSTRAINTS_HEADER}"
				COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code
					"${WAYLAND_POINTER_CONSTRAINTS_XML}" "${WAYLAND_POINTER_CONSTRAINTS_SOURCE}"
				DEPENDS "${WAYLAND_POINTER_CONSTRAINTS_XML}"
				COMMENT "Generating Wayland pointer-constraints protocol bindings"
				VERBATIM)
			add_custom_command(
				OUTPUT "${WAYLAND_RELATIVE_POINTER_HEADER}" "${WAYLAND_RELATIVE_POINTER_SOURCE}"
				COMMAND "${CMAKE_COMMAND}" -E make_directory "${CHIAKI_WAYLAND_GENERATED_DIR}"
				COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header
					"${WAYLAND_RELATIVE_POINTER_XML}" "${WAYLAND_RELATIVE_POINTER_HEADER}"
				COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code
					"${WAYLAND_RELATIVE_POINTER_XML}" "${WAYLAND_RELATIVE_POINTER_SOURCE}"
				DEPENDS "${WAYLAND_RELATIVE_POINTER_XML}"
				COMMENT "Generating Wayland relative-pointer protocol bindings"
				VERBATIM)
			list(APPEND SOURCE_FILES
				"${WAYLAND_POINTER_CONSTRAINTS_HEADER}"
				"${WAYLAND_POINTER_CONSTRAINTS_SOURCE}"
				"${WAYLAND_RELATIVE_POINTER_HEADER}"
				"${WAYLAND_RELATIVE_POINTER_SOURCE}")
		endif()
	endif()
endif()

if(APPLE)
	list(APPEND RESOURCE_FILES "chiaking.icns")
elseif(WIN32)
	configure_file(
		${CMAKE_CURRENT_SOURCE_DIR}/chiaking.rc.in
		${CMAKE_CURRENT_SOURCE_DIR}/chiaking.rc
		@ONLY)
	list(APPEND RESOURCE_FILES "chiaking.rc")
endif()

if(CHIAKI_ENABLE_STEAMDECK_NATIVE AND LINUX)
	list(APPEND SOURCE_FILES
		include/sdinputcontext.h
		src/sdinputcontext.cpp
	)
endif()

if(APPLE)
	list(APPEND SOURCE_FILES
		include/macMicPermission.h
		src/macMicPermission.m
		include/macWakeSleep.h
		src/macWakeSleep.cpp
	)
elseif(WIN32)
	list(APPEND SOURCE_FILES
		include/windowsWakeSleep.h
		src/windowsWakeSleep.cpp
	)
endif()

add_executable(chiaki WIN32
		${RESOURCE_FILES}
		${SOURCE_FILES}
)
target_include_directories(chiaki PRIVATE include)
if(CHIAKI_HAVE_WAYLAND_POINTER_LOCK)
	target_include_directories(chiaki PRIVATE "${CHIAKI_WAYLAND_GENERATED_DIR}")
	target_compile_definitions(chiaki PRIVATE CHIAKI_HAVE_WAYLAND_POINTER_LOCK)
	target_link_libraries(chiaki Qt6::WaylandClient PkgConfig::WAYLAND_CLIENT)
endif()

add_library(placebo-libav-impl src/libav_impl.c)
target_link_libraries(placebo-libav-impl PkgConfig::LIBPLACEBO FFMPEG::avcodec FFMPEG::avutil FFMPEG::avformat)
target_link_libraries(chiaki PkgConfig::LIBPLACEBO placebo-libav-impl)

target_link_libraries(chiaki chiaki-lib)
if(CHIAKI_ENABLE_CLI)
	add_definitions(-DCHIAKI_ENABLE_CLI)
	target_link_libraries(chiaki chiaki-cli-lib)
endif()

target_link_libraries(chiaki Qt::Core Qt::Gui Qt::GuiPrivate Qt::Concurrent Qt::Svg Qt::Qml Qt::Quick Qt::Widgets)
if (${Qt6DBus_FOUND} AND NOT WIN32)
	target_link_libraries(chiaki Qt::DBus)
if (NOT APPLE)
	target_compile_definitions(chiaki PRIVATE CHIAKI_HAVE_DBUS)
endif()
endif()
if (${Qt6WebEngineQuick_FOUND})
	target_link_libraries(chiaki Qt::WebEngineQuick)
	target_compile_definitions(chiaki PRIVATE CHIAKI_HAVE_WEBENGINE)
endif()
target_link_libraries(chiaki SDL2::SDL2)
if(CHIAKI_ENABLE_SPEEX)
  target_link_libraries(chiaki PkgConfig::SpeexDSP)
  target_compile_definitions(chiaki PRIVATE CHIAKI_GUI_ENABLE_SPEEX)
endif()
if(CHIAKI_GUI_ENABLE_SDL_GAMECONTROLLER)
	target_compile_definitions(chiaki PRIVATE CHIAKI_GUI_ENABLE_SDL_GAMECONTROLLER)
endif()
if(CHIAKI_ENABLE_SETSU)
	target_link_libraries(chiaki setsu)
	target_compile_definitions(chiaki PRIVATE CHIAKI_GUI_ENABLE_SETSU)
endif()
if(CHIAKI_ENABLE_STEAMDECK_NATIVE)
	target_link_libraries(chiaki sdeck)
	target_compile_definitions(chiaki PRIVATE QT_STATICPLUGIN CHIAKI_GUI_ENABLE_STEAMDECK_NATIVE)
endif()
if(CHIAKI_ENABLE_STEAM_SHORTCUT)
	target_link_libraries(chiaki cpp-steam-tools)
	target_compile_definitions(chiaki PRIVATE CHIAKI_GUI_ENABLE_STEAM_SHORTCUT)
endif()
if(NOT CHIAKI_ENABLE_FFMPEG_DECODER)
	message(FATAL_ERROR "Chiaki GUI requires CHIAKI_ENABLE_FFMPEG_DECODER=ON")
endif()
if(APPLE)
	target_link_libraries(chiaki "-framework AVFoundation" "-framework IOKit")
endif()

# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fanalyzer")
set_target_properties(chiaki PROPERTIES
		MACOSX_BUNDLE TRUE
		MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/MacOSXBundleInfo.plist.in"
		MACOSX_BUNDLE_BUNDLE_NAME chiaki-ng
		MACOSX_BUNDLE_BUNDLE_VERSION ${CHIAKI_VERSION}
		MACOSX_BUNDLE_COPYRIGHT "thestr4ng3r (AGPLv3)"
		MACOSX_BUNDLE_GUI_IDENTIFIER "org.streetpea.chiaking"
		MACOSX_BUNDLE_ICON_FILE chiaking.icns
		RESOURCE "${RESOURCE_FILES}")

install(TARGETS chiaki
		RUNTIME DESTINATION bin
		BUNDLE DESTINATION bin)
install(FILES chiaking.desktop DESTINATION share/applications)
install(FILES chiaking.png DESTINATION share/icons/hicolor/512x512/apps)
install(FILES io.github.streetpea.Chiaki4deck.appdata.xml DESTINATION share/metainfo)
