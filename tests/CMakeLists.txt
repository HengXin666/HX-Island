# islandcore unit tests: offscreen, no network beyond loopback, no real D-Bus
find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

function(island_test name)
    add_executable(${name} ${name}.cpp ${ARGN})
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    target_link_libraries(${name} PRIVATE islandcore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/island-test;DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/island-test")
endfunction()

island_test(tst_hub fake_provider.h)
# config.json round trip (settings window writes), pages keys, the live watcher and applyConfig
island_test(tst_config)
# the settings window's controller: key writes, the city search against a loopback geocoder, the page list
island_test(tst_settings ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/settings_controller.cpp)
# every settings window control: its write reaches the island's reader live (docs/settings-audit.md)
island_test(tst_settings_audit ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/settings_controller.cpp)
target_include_directories(tst_settings_audit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_include_directories(tst_settings PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
# the window side's defaults: the resident bar shows when hx-island.conf is absent (#118)
island_test(tst_island_config ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/island_config.cpp)
target_include_directories(tst_island_config PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
island_test(tst_reminders)
island_test(tst_webx)
island_test(tst_pxy)
island_test(tst_voice)
island_test(tst_dbus)
island_test(tst_bootstrap fake_provider.h)
island_test(tst_tray)
target_compile_definitions(tst_tray PRIVATE ISLAND_TEST_ICON="${CMAKE_CURRENT_SOURCE_DIR}/../assets/hx-island.png")
island_test(tst_mpris)
island_test(tst_net)
# weather: fixture replies, next rain, cache, the provider against a loopback fake web
island_test(tst_weather)
target_compile_definitions(tst_weather PRIVATE WEATHER_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/weather")

# the agenda: todo recurrence and the field's parser, .ics reading (tests/fixtures/agenda), the provider end to end
foreach(t tst_agenda tst_ics tst_agenda_provider)
    island_test(${t})
    target_compile_definitions(${t} PRIVATE ISLAND_TEST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    set_property(TEST ${t} APPEND PROPERTY ENVIRONMENT "TZ=Asia/Shanghai")
endforeach()

island_test(tst_notify)
# the notify monitor against a private dbus-daemon and a fake notification server (skipped without dbus-daemon)
island_test(tst_notify_bus)
# WeChat / QQ instances: identity rules, the fixture, a fake tray item and notifications on a private dbus-daemon
island_test(tst_messengers)
island_test(tst_shelf)
island_test(tst_clip)
island_test(tst_state_files)
# packaging/install-appimage.sh around HX-UI-Qt's hx-appimage-install.sh, with fake AppImages and systemctl
add_test(NAME test_install_appimage
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/test_install_appimage.sh ${hxuiqt_SOURCE_DIR}/packaging/hx-appimage-install.sh)

# every icon draws (providers, fixtures, fallbacks) and the app icon provider
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)
island_test(tst_icons ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/app_icon_provider.cpp)
target_include_directories(tst_icons PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_icons PRIVATE Qt6::Quick)
target_compile_definitions(tst_icons PRIVATE HXUI_ICONS_QML="${hxuiqt_SOURCE_DIR}/src/generated/Icons.qml"
    ISLAND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

# the input method environment: Wayland text-input first, the requested module as fallback, never xcb
island_test(tst_im_env ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/im_env.cpp)
target_include_directories(tst_im_env PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# the island never changes page by itself (selection state machine, pin persisted)
island_test(tst_page_focus ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
target_include_directories(tst_page_focus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# pages with nothing to show leave the island: content rules, the visible list, the nearest-page fallback
island_test(tst_page_registry ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_registry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/hub_access.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
target_include_directories(tst_page_registry PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# HX 应用 (岛仔's 工作台 slot): the owner's HX apps' cards feed it, C++ and island.js route alike
island_test(tst_hx_apps ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_registry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/hub_access.cpp)
target_include_directories(tst_hx_apps PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_hx_apps PRIVATE Qt6::Qml)
target_compile_definitions(tst_hx_apps PRIVATE ISLAND_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/island.js")

# the song bars' band levels from synthetic tones and silence
island_test(tst_spectrum ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/spectrum.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/ambient_fx.cpp)
target_include_directories(tst_spectrum PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# the song's play / pause button clicked through the real island against a fake MPRIS player on a private bus.
# The island's QML is loaded from a plain copy of the module (no qrc), built from the same files as the app's
find_package(Qt6 6.8 REQUIRED COMPONENTS DBus)
set(_islandqml ${CMAKE_CURRENT_BINARY_DIR}/qml/IslandUi)
set(_qmldir "module IslandUi\n")
set(_copies)
foreach(f ${ISLAND_QML})
    get_filename_component(n ${f} NAME)
    get_filename_component(t ${f} NAME_WE)
    if(n MATCHES "\\.qml$")
        # the app's singletons (Dz: QT_QML_SINGLETON_TYPE in the top CMakeLists) are singletons here too, or
        # every Dz.k* reads undefined
        get_source_file_property(_single ${f} DIRECTORY ${PROJECT_SOURCE_DIR} QT_QML_SINGLETON_TYPE)
        if(_single)
            string(APPEND _qmldir "singleton ")
        endif()
        string(APPEND _qmldir "${t} 1.0 ${n}\n")
    endif()
    add_custom_command(OUTPUT ${_islandqml}/${n} COMMAND ${CMAKE_COMMAND} -E copy_if_different ${f} ${_islandqml}/${n}
        DEPENDS ${f} VERBATIM)
    list(APPEND _copies ${_islandqml}/${n})
endforeach()
add_custom_command(OUTPUT ${_islandqml}/face.png
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/../assets/face-128.png ${_islandqml}/face.png
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../assets/face-128.png VERBATIM)
list(APPEND _copies ${_islandqml}/face.png)
file(WRITE ${_islandqml}/qmldir "${_qmldir}")
add_custom_target(tst_media_click_qml DEPENDS ${_copies})
island_test(tst_media_click ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_media_click tst_media_click_qml)
target_include_directories(tst_media_click PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_media_click PRIVATE Qt6::Quick Qt6::DBus)
hxui_link(tst_media_click)
target_compile_definitions(tst_media_click PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml")

# opened, the island's pages are locked: provider updates change values in place, never the page list or its items
island_test(tst_expand_lock ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp fake_provider.h ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_expand_lock tst_media_click_qml)
target_include_directories(tst_expand_lock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_expand_lock PRIVATE Qt6::Quick)
hxui_link(tst_expand_lock)
target_compile_definitions(tst_expand_lock PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml")

# the song bars listen to the output the playing player is routed to
island_test(tst_audio_route ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/audio_route.cpp)
target_include_directories(tst_audio_route PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# the ambient light: album art colours, the halo image, the halos' motion stays smooth and bounded
island_test(tst_ambient ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/ambient.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/art_palette.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/glow_provider.cpp)
target_include_directories(tst_ambient PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_ambient PRIVATE Qt6::Quick)

# the KWin script loads against KWin 6.8's real signals and reports the focused and fullscreen outputs
find_package(Qt6 6.8 REQUIRED COMPONENTS Qml)
island_test(tst_kwin_script)
target_link_libraries(tst_kwin_script PRIVATE Qt6::Qml)
target_compile_definitions(tst_kwin_script PRIVATE
    ISLAND_KWIN_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/../kwin/hx-island/contents/code/main.js")

# the glyph row, the underlined glyph and the page shown stay the same card while the hub re-sorts
island_test(tst_tab_sync ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp fake_provider.h ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_tab_sync tst_media_click_qml)
target_include_directories(tst_tab_sync PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_tab_sync PRIVATE Qt6::Quick)
hxui_link(tst_tab_sync)
target_compile_definitions(tst_tab_sync PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml")

# hovering a tray icon names it: the line under the grid and the Tooltip (the real island, pointer driven)
island_test(tst_tray_hover ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp fake_provider.h ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_tray_hover tst_media_click_qml)
target_include_directories(tst_tray_hover PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_tray_hover PRIVATE Qt6::Quick)
hxui_link(tst_tray_hover)
target_compile_definitions(tst_tray_hover PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml")

# never pop the island for what the user already looks at: an activity of the app in front is not live
island_test(tst_front_apps ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp fake_provider.h ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_front_apps tst_media_click_qml)
target_include_directories(tst_front_apps PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_front_apps PRIVATE Qt6::Quick)
hxui_link(tst_front_apps)
target_compile_definitions(tst_front_apps PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml"
    ISLAND_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/island.js")

# the island's silhouette: qml/dzshape.js gives 岛仔's outline rows (daozai src/shape.rs), one seamless outline
island_test(tst_dz_shape)
target_link_libraries(tst_dz_shape PRIVATE Qt6::Qml)
target_compile_definitions(tst_dz_shape PRIVATE DZSHAPE_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/dzshape.js")

# the resident bar: qml/dzbar.js places the collapsed island's items where daozai src/bar_layout.rs does
island_test(tst_dz_bar)
target_link_libraries(tst_dz_bar PRIVATE Qt6::Qml)
target_compile_definitions(tst_dz_bar PRIVATE DZBAR_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/dzbar.js")

# AI quota: Claude Code statusline / Codex rollout fixtures parsed, the card and pill rule, file changes wake it
island_test(tst_aiquota)
target_compile_definitions(tst_aiquota PRIVATE AIQUOTA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/aiquota")
find_package(PkgConfig REQUIRED)
pkg_check_modules(SQLITE3_T REQUIRED IMPORTED_TARGET sqlite3) # the test writes a fake CC Switch database
target_link_libraries(tst_aiquota PRIVATE PkgConfig::SQLITE3_T)
# system notices: event -> card, the sources' change detection, the card leaving by itself
island_test(tst_osd)

# wireless: BlueZ + UPower as a read-only client, against fakes on a private dbus-daemon (skipped without dbus-daemon)
island_test(tst_wireless)

# 音乐氛围光 (#v1): the ambient light captures sound only while a song plays and the effect is on
# and (#173) every bar kicks on the beat, 200 % / sensitivity scale it, each placement's layer-shell surface size
island_test(tst_ambient_light ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/edge_light_window.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/layer_shell.cpp)
target_include_directories(tst_ambient_light PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_ambient_light PRIVATE Qt6::Quick)
target_compile_definitions(tst_ambient_light PRIVATE ISLAND_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../qml")

# the expanded island's page dots: one per page of island.js pageRing, in its order, a turn moves one; qml/dzdots.js
# springs and lays them out as daozai src/app.rs does and opens the page dock (fisheye, hover dwell)
island_test(tst_dz_dots)
target_link_libraries(tst_dz_dots PRIVATE Qt6::Qml)
target_compile_definitions(tst_dz_dots PRIVATE ISLAND_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/island.js"
    DZDOTS_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/dzdots.js" DZANIM_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/dzanim.js")

# children of the island get the environment it started with (QSG_RENDER_LOOP, controls style, IM, QPA) (#117)
island_test(tst_launch_env)
target_include_directories(tst_launch_env PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# the resident clock's text and its next tick (qml/dzclock.js)
island_test(tst_dz_clock)
target_link_libraries(tst_dz_clock PRIVATE Qt6::Qml)
target_compile_definitions(tst_dz_clock PRIVATE DZCLOCK_JS="${CMAKE_CURRENT_SOURCE_DIR}/../qml/dzclock.js")

# the resident bar's quota rings: startup, the bell and quota refreshes with 置物架 / optional pages off log no QML
# TypeError (the owner's journal: ResidentBar.qml:249 'slot' of null, once per ring, whenever the bell rang)
island_test(tst_resident_quota ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/dz_mesh.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp fake_provider.h ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
add_dependencies(tst_resident_quota tst_media_click_qml)
target_include_directories(tst_resident_quota PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_resident_quota PRIVATE Qt6::Quick)
hxui_link(tst_resident_quota)
target_compile_definitions(tst_resident_quota PRIVATE ISLAND_QML_IMPORT="${CMAKE_CURRENT_BINARY_DIR}/qml")

# 消息「沿光」: daozai src/message_light.rs's own tests on the ported mesh (src/ui/message_light.cpp)
island_test(tst_message_light ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/message_light.cpp)
target_include_directories(tst_message_light PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_message_light PRIVATE Qt6::Quick)
