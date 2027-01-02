# islandcore: cards, providers, ProviderHub and the tray host (QtGui only for tray icons); no QtQuick, linked by the island app and the tests
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui DBus Network Qml)

set(ISLAND_PROVIDERS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../providers)

add_library(islandcore STATIC
    card.h card.cpp
    config.h config.cpp
    http.h http.cpp
    provider.h provider.cpp
    activation.h activation.cpp
    window_tasks.h window_tasks.cpp
    provider_hub.h provider_hub.cpp
    active_output.h
    sound_player.h sound_player.cpp
    sse_parser.h sse_parser.cpp
    bootstrap.h bootstrap.cpp
    state_json.h state_json.cpp
    tray_types.h
    tray_parse.h tray_parse.cpp
    tray_dbus_types.h tray_dbus_types.cpp
    tray_model.h tray_model.cpp
    tray_menu.h tray_menu.cpp
    tray_host.h tray_host.cpp
    app_lookup.h app_lookup.cpp
    tray_plasma.h tray_plasma.cpp
    ${ISLAND_PROVIDERS_DIR}/agenda_model.h ${ISLAND_PROVIDERS_DIR}/agenda_model.cpp
    ${ISLAND_PROVIDERS_DIR}/agenda_provider.h ${ISLAND_PROVIDERS_DIR}/agenda_provider.cpp ${ISLAND_PROVIDERS_DIR}/agenda_cards.cpp
    ${ISLAND_PROVIDERS_DIR}/caldav_client.h ${ISLAND_PROVIDERS_DIR}/caldav_client.cpp
    ${ISLAND_PROVIDERS_DIR}/ics_parse.h ${ISLAND_PROVIDERS_DIR}/ics_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/clip_parse.h ${ISLAND_PROVIDERS_DIR}/clip_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/clip_provider.h ${ISLAND_PROVIDERS_DIR}/clip_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/aiquota_parse.h ${ISLAND_PROVIDERS_DIR}/aiquota_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/aiquota_local.h ${ISLAND_PROVIDERS_DIR}/aiquota_local.cpp
    ${ISLAND_PROVIDERS_DIR}/aiquota_provider.h ${ISLAND_PROVIDERS_DIR}/aiquota_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/dbus_provider.h ${ISLAND_PROVIDERS_DIR}/dbus_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/hako_provider.h ${ISLAND_PROVIDERS_DIR}/hako_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/messengers_proc.h ${ISLAND_PROVIDERS_DIR}/messengers_proc.cpp
    ${ISLAND_PROVIDERS_DIR}/messengers_provider.h ${ISLAND_PROVIDERS_DIR}/messengers_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/mpris_provider.h ${ISLAND_PROVIDERS_DIR}/mpris_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/studio_lyrics.h ${ISLAND_PROVIDERS_DIR}/studio_lyrics.cpp
    ${ISLAND_PROVIDERS_DIR}/media_kind.h ${ISLAND_PROVIDERS_DIR}/media_kind.cpp
    ${ISLAND_PROVIDERS_DIR}/net_provider.h ${ISLAND_PROVIDERS_DIR}/net_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/notify_parse.h ${ISLAND_PROVIDERS_DIR}/notify_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/notify_monitor.h ${ISLAND_PROVIDERS_DIR}/notify_monitor.cpp
    ${ISLAND_PROVIDERS_DIR}/notify_server.h ${ISLAND_PROVIDERS_DIR}/notify_server.cpp
    ${ISLAND_PROVIDERS_DIR}/notify_provider.h ${ISLAND_PROVIDERS_DIR}/notify_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/osd_event.h ${ISLAND_PROVIDERS_DIR}/osd_event.cpp
    ${ISLAND_PROVIDERS_DIR}/osd_provider.h ${ISLAND_PROVIDERS_DIR}/osd_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/osd_sources.h ${ISLAND_PROVIDERS_DIR}/osd_session.cpp ${ISLAND_PROVIDERS_DIR}/osd_system.cpp
    ${ISLAND_PROVIDERS_DIR}/pxy_parse.h ${ISLAND_PROVIDERS_DIR}/pxy_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/pxy_provider.h ${ISLAND_PROVIDERS_DIR}/pxy_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/reminder_engine.h ${ISLAND_PROVIDERS_DIR}/reminder_engine.cpp
    ${ISLAND_PROVIDERS_DIR}/reminder_scheduler.h ${ISLAND_PROVIDERS_DIR}/reminder_scheduler.cpp
    ${ISLAND_PROVIDERS_DIR}/shelf_store.h ${ISLAND_PROVIDERS_DIR}/shelf_store.cpp
    ${ISLAND_PROVIDERS_DIR}/shelf_provider.h ${ISLAND_PROVIDERS_DIR}/shelf_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/top_provider.h ${ISLAND_PROVIDERS_DIR}/top_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/voice_provider.h ${ISLAND_PROVIDERS_DIR}/voice_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/webx_client.h ${ISLAND_PROVIDERS_DIR}/webx_client.cpp
    ${ISLAND_PROVIDERS_DIR}/webx_provider.h ${ISLAND_PROVIDERS_DIR}/webx_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/weather_parse.h ${ISLAND_PROVIDERS_DIR}/weather_parse.cpp
    ${ISLAND_PROVIDERS_DIR}/weather_provider.h ${ISLAND_PROVIDERS_DIR}/weather_provider.cpp
    ${ISLAND_PROVIDERS_DIR}/portal_location.h ${ISLAND_PROVIDERS_DIR}/portal_location.cpp
    ${ISLAND_PROVIDERS_DIR}/wireless_provider.h ${ISLAND_PROVIDERS_DIR}/wireless_provider.cpp
)
set_target_properties(islandcore PROPERTIES AUTOMOC ON)
# the messengers provider's fixture (HX_ISLAND_FAKE_MESSENGERS=1, --fixtures): 2 WeChat + 1 QQ, the first two unread
qt_add_resources(islandcore messengers_fixture
    PREFIX /hx-island
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/messengers.json
          ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/windows.json)
target_compile_features(islandcore PUBLIC cxx_std_20)
target_include_directories(islandcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/.. )
target_link_libraries(islandcore PUBLIC Qt6::Core Qt6::Gui Qt6::DBus Qt6::Network Qt6::Qml)
# StateFile for the providers' JSON, the swap guard for main
target_link_libraries(islandcore PUBLIC HxUi::UpdateCore)
# the notify provider's monitor is its own libdbus connection (QtDBus cannot be a BecomeMonitor connection)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DBUS1 REQUIRED IMPORTED_TARGET dbus-1)
target_link_libraries(islandcore PRIVATE PkgConfig::DBUS1)
# CC Switch keeps its providers in sqlite: aiquota_local.cpp opens it read only with the C library (no QtSql, whose
# AppImage deployment drags in every SQL driver)
pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)
target_link_libraries(islandcore PRIVATE PkgConfig::SQLITE3)
target_compile_definitions(islandcore PRIVATE QT_NO_CAST_FROM_ASCII QT_NO_URL_CAST_FROM_STRING)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(islandcore PRIVATE -Wall -Wextra)
endif()
