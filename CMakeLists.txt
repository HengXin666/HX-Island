# hx-island: 灵动岛 for KDE Plasma 6 Wayland. One layer-shell surface per screen, cards from islandcore (docs/contract.md)
cmake_minimum_required(VERSION 3.21)
project(hx-island VERSION 0.6.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

# Native install links the system LayerShellQt; without it the island is a plain always-on-top window (dev, CI, shots)
find_package(LayerShellQt QUIET)

# HX-UI-Qt lives next to HX-Island under the same GitHub owner: derive its URL from this repo's origin, as HX-Hako's
# gui/CMakeLists.txt does, so no owner name is written here. CI passes -DHXUI_GIT. Local checkout:
# -DFETCHCONTENT_SOURCE_DIR_HXUIQT=<dir>
set(_hxui_default "")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} remote get-url origin
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE _origin OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _rc)
    if(_rc EQUAL 0 AND _origin MATCHES "HX-Island")
        string(REPLACE "HX-Island" "HX-UI-Qt" _hxui_default "${_origin}")
    endif()
endif()
set(HXUI_GIT "${_hxui_default}" CACHE STRING "git URL of HX-UI-Qt (default: origin with HX-Island -> HX-UI-Qt)")
if(HXUI_GIT STREQUAL "" AND NOT FETCHCONTENT_SOURCE_DIR_HXUIQT)
    message(FATAL_ERROR "cannot derive the HX-UI-Qt URL from git origin; pass -DHXUI_GIT=<url>")
endif()

include(FetchContent)
FetchContent_Declare(HxUiQt
    GIT_REPOSITORY ${HXUI_GIT}
    GIT_TAG        v0.25.0
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(HxUiQt)

# islandcore (src/core, owned by the core library) provides ProviderHub = QML singleton `Hub` in module `Island`.
# ISLAND_FAKE_HUB builds the window side alone: only the fixture hub, no islandcore
set(_fake_default ON)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/core/CMakeLists.txt)
    set(_fake_default OFF)
endif()
option(ISLAND_FAKE_HUB "build without islandcore, fixture hub only" ${_fake_default})
if(NOT ISLAND_FAKE_HUB)
    add_subdirectory(src/core)
endif()

qt_add_executable(hx-island
    src/main.cpp
    src/ui/app_options.cpp src/ui/app_options.h
    src/ui/island_config.cpp src/ui/island_config.h
    src/ui/fixture_hub.cpp src/ui/fixture_hub.h
    src/ui/hub_access.cpp src/ui/hub_access.h
    src/ui/page_focus.cpp src/ui/page_focus.h
    src/ui/page_registry.cpp src/ui/page_registry.h
    src/ui/spectrum.cpp src/ui/spectrum.h
    src/ui/audio_route.cpp src/ui/audio_route.h
    src/ui/audio_levels.cpp src/ui/audio_levels.h
    src/ui/ambient.cpp src/ui/ambient.h
    src/ui/ambient_fx.cpp src/ui/ambient_fx.h
    src/ui/art_palette.cpp src/ui/art_palette.h
    src/ui/glow_provider.cpp src/ui/glow_provider.h
    src/ui/layer_shell.cpp src/ui/layer_shell.h
    src/ui/xdg_activation.cpp src/ui/xdg_activation.h
    src/ui/plasma_windows.cpp src/ui/plasma_windows.h
    src/ui/im_env.cpp src/ui/im_env.h
    src/ui/edge_light_window.cpp src/ui/edge_light_window.h
    src/ui/surface_window.cpp src/ui/surface_window.h
    src/ui/dz_mesh.cpp src/ui/dz_mesh.h
    src/ui/message_light.cpp src/ui/message_light.h
    src/ui/screen_manager.cpp src/ui/screen_manager.h
    src/ui/reminder_controller.cpp src/ui/reminder_controller.h
    src/ui/shooter.cpp src/ui/shooter.h
    src/ui/memory_report.cpp src/ui/memory_report.h
    src/ui/app_icon_provider.cpp src/ui/app_icon_provider.h
    src/ui/art_provider.cpp src/ui/art_provider.h)
if(NOT ISLAND_FAKE_HUB) # the tray drawer needs islandcore's tray host
    target_sources(hx-island PRIVATE
        src/ui/tray_icon_provider.cpp src/ui/tray_icon_provider.h
        src/ui/fixture_tray.cpp src/ui/fixture_tray.h
        src/ui/tray_cli.cpp src/ui/tray_cli.h
        src/ui/todo_cli.cpp src/ui/todo_cli.h
        src/ui/settings_controller.cpp src/ui/settings_controller.h
        src/ui/settings_window.cpp src/ui/settings_window.h
        src/ui/swap_check.cpp src/ui/swap_check.h)
endif()
target_include_directories(hx-island PRIVATE src)
target_compile_options(hx-island PRIVATE -Wall -Wextra)
target_compile_definitions(hx-island PRIVATE HX_ISLAND_VERSION="${PROJECT_VERSION}")

file(GLOB ISLAND_QML CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml ${CMAKE_CURRENT_SOURCE_DIR}/qml/*.js
    ${CMAKE_CURRENT_SOURCE_DIR}/qml/pages/*.qml ${CMAKE_CURRENT_SOURCE_DIR}/qml/settings/*.qml) # pages/ and settings/
                                                                     # are flattened into the module by the alias below
list(SORT ISLAND_QML)
foreach(f ${ISLAND_QML})
    get_filename_component(n ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${n})
endforeach()
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/qml/Dz.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# the resident bar's AI service logos and wireless device icons (岛仔's, see assets/ai-icons/LICENSE and
# assets/device-icons/LICENSE.txt), loaded by ResidentBar as "assets/ai-icons/<provider>.png" / "assets/device-icons/<kind>.png" (岛仔's SVGs rendered at 48 px)
file(GLOB ISLAND_RESIDENT_ICONS CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} assets/ai-icons/*.png assets/device-icons/*.png
    assets/messengers/*.png) # WeChat / QQ (岛仔 src/messenger.rs, assets/messengers/LICENSE)
list(SORT ISLAND_RESIDENT_ICONS)
# the island's own mark (the blog mascot): face.png in the pill / tray toggle, hx-island.png the window icon
set_source_files_properties(assets/face-128.png PROPERTIES QT_RESOURCE_ALIAS face.png)
qt_add_qml_module(hx-island
    URI IslandUi
    VERSION 1.0
    QML_FILES ${ISLAND_QML}
    RESOURCES assets/face-128.png assets/hx-island.png ${ISLAND_RESIDENT_ICONS})
target_link_libraries(hx-island PRIVATE Qt6::Quick Qt6::QuickControls2)
hxui_link(hx-island)

if(LayerShellQt_FOUND)
    target_link_libraries(hx-island PRIVATE LayerShellQt::Interface)
    target_compile_definitions(hx-island PRIVATE HAS_LAYERSHELL)
    # layer_shell.cpp guards each call by the release that added it: setDesiredSize 6.4, setActivateOnShow 6.5,
    # setScreen 6.6 (Debian 13 ships 6.3.4, Plasma 6.8 has 6.8.x). 6.6 is passed as 606
    string(REGEX MATCH "^([0-9]+)\\.([0-9]+)" _lsq_match "${LayerShellQt_VERSION}")
    math(EXPR _lsq_version "${CMAKE_MATCH_1} * 100 + ${CMAKE_MATCH_2}")
    target_compile_definitions(hx-island PRIVATE HX_LAYERSHELL_VERSION=${_lsq_version})
    message(STATUS "hx-island: LayerShellQt ${LayerShellQt_VERSION} found, one layer-shell surface per screen")
else()
    message(STATUS "hx-island: no LayerShellQt, plain always-on-top windows")
endif()
# the song bars and the ambient light read the real output level from PipeWire; without it neither is drawn
# (src/ui/audio_levels.h)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(PIPEWIRE QUIET IMPORTED_TARGET libpipewire-0.3)
endif()
if(PIPEWIRE_FOUND)
    target_link_libraries(hx-island PRIVATE PkgConfig::PIPEWIRE)
    target_compile_definitions(hx-island PRIVATE HAS_PIPEWIRE)
    message(STATUS "hx-island: libpipewire ${PIPEWIRE_VERSION} found, song bars follow the real output level")
else()
    message(STATUS "hx-island: no libpipewire-0.3, song bars hidden")
endif()

# xdg-activation tokens for the apps a notification click hands focus to (src/ui/xdg_activation.h): wayland-client,
# wayland-scanner and Qt's private Gui headers (the island surface's wl_surface). Without them clicks carry no token
find_package(Qt6 QUIET COMPONENTS GuiPrivate) # its own package from Qt 6.9; part of Gui before
if(PkgConfig_FOUND)
    pkg_check_modules(WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
endif()
find_program(WAYLAND_SCANNER wayland-scanner)
if(NOT ISLAND_FAKE_HUB AND TARGET Qt6::GuiPrivate AND WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
    enable_language(C)
    set(_xdga_xml ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/protocols/xdg-activation-v1.xml)
    set(_xdga_dir ${CMAKE_CURRENT_BINARY_DIR}/wayland-protocols)
    file(MAKE_DIRECTORY ${_xdga_dir})
    add_custom_command(OUTPUT ${_xdga_dir}/xdg-activation-v1-client-protocol.h
        COMMAND ${WAYLAND_SCANNER} client-header ${_xdga_xml} ${_xdga_dir}/xdg-activation-v1-client-protocol.h
        DEPENDS ${_xdga_xml} VERBATIM)
    add_custom_command(OUTPUT ${_xdga_dir}/xdg-activation-v1-protocol.c
        COMMAND ${WAYLAND_SCANNER} private-code ${_xdga_xml} ${_xdga_dir}/xdg-activation-v1-protocol.c
        DEPENDS ${_xdga_xml} VERBATIM)
    target_sources(hx-island PRIVATE ${_xdga_dir}/xdg-activation-v1-client-protocol.h ${_xdga_dir}/xdg-activation-v1-protocol.c)
    target_include_directories(hx-island PRIVATE ${_xdga_dir})
    target_link_libraries(hx-island PRIVATE Qt6::GuiPrivate PkgConfig::WAYLAND_CLIENT)
    target_compile_definitions(hx-island PRIVATE HAS_XDG_ACTIVATION)
    message(STATUS "hx-island: xdg-activation tokens for notification clicks")
    # the left rail's running windows (src/ui/plasma_windows.h): KWin's org_kde_plasma_window_management, read-only
    set(_pwm_xml ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/protocols/plasma-window-management.xml)
    add_custom_command(OUTPUT ${_xdga_dir}/plasma-window-management-client-protocol.h
        COMMAND ${WAYLAND_SCANNER} client-header ${_pwm_xml} ${_xdga_dir}/plasma-window-management-client-protocol.h
        DEPENDS ${_pwm_xml} VERBATIM)
    add_custom_command(OUTPUT ${_xdga_dir}/plasma-window-management-protocol.c
        COMMAND ${WAYLAND_SCANNER} private-code ${_pwm_xml} ${_xdga_dir}/plasma-window-management-protocol.c
        DEPENDS ${_pwm_xml} VERBATIM)
    target_sources(hx-island PRIVATE ${_xdga_dir}/plasma-window-management-client-protocol.h ${_xdga_dir}/plasma-window-management-protocol.c)
    target_compile_definitions(hx-island PRIVATE HAS_PLASMA_WM)
else()
    message(STATUS "hx-island: no wayland-client/wayland-scanner/Qt private Gui headers, notification clicks carry no activation token")
endif()

if(NOT ISLAND_FAKE_HUB)
    target_link_libraries(hx-island PRIVATE islandcore)
    target_compile_definitions(hx-island PRIVATE ISLAND_REAL_HUB)
endif()

include(GNUInstallDirs)
install(TARGETS hx-island RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/hx-island.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES assets/hx-island.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
# the KWin script (focused and fullscreen outputs); packaging/install-appimage.sh installs it for the user
install(DIRECTORY kwin/hx-island DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts)
configure_file(packaging/hx-island.service.in ${CMAKE_CURRENT_BINARY_DIR}/hx-island.service @ONLY)
# <prefix>/share/systemd/user is on the user unit path for ~/.local and /usr alike
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/hx-island.service DESTINATION ${CMAKE_INSTALL_DATADIR}/systemd/user)

include(CTest)
if(BUILD_TESTING AND NOT ISLAND_FAKE_HUB AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
    add_subdirectory(tests)
endif()
# window side smoke test: every fixture scene renders in both themes (offscreen)
if(BUILD_TESTING)
    add_test(NAME island_shots
        COMMAND hx-island --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
                --screenshot-dir ${CMAKE_CURRENT_BINARY_DIR}/shots --screenshot-all)
    set_tests_properties(island_shots PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
    if(NOT ISLAND_FAKE_HUB)
        # the settings window, every section in both themes from fixtures/settings-config.json, at 1x and 2x
        add_test(NAME settings_shots
            COMMAND hx-island --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/fixtures --settings-shots ${CMAKE_CURRENT_BINARY_DIR}/shots)
        add_test(NAME settings_shots_2x
            COMMAND hx-island --fixtures ${CMAKE_CURRENT_SOURCE_DIR}/fixtures --settings-shots ${CMAKE_CURRENT_BINARY_DIR}/shots)
        set_tests_properties(settings_shots PROPERTIES ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/island-test" TIMEOUT 60)
        set_tests_properties(settings_shots_2x PROPERTIES ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=2;DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/island-test" TIMEOUT 60)
    endif()
endif()
