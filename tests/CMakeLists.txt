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
island_test(tst_reminders)
island_test(tst_webx)
island_test(tst_pxy)
island_test(tst_voice)
island_test(tst_dbus)
island_test(tst_bootstrap fake_provider.h)
island_test(tst_tray)
island_test(tst_mpris)
island_test(tst_net)

# every icon draws (providers, fixtures, fallbacks) and the app icon provider
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick)
island_test(tst_icons ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/app_icon_provider.cpp)
target_include_directories(tst_icons PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_link_libraries(tst_icons PRIVATE Qt6::Quick)
target_compile_definitions(tst_icons PRIVATE HXUI_ICONS_QML="${hxuiqt_SOURCE_DIR}/src/generated/Icons.qml"
    ISLAND_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")

# the island never changes page by itself (selection state machine, pin persisted)
island_test(tst_page_focus ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/page_focus.cpp)
target_include_directories(tst_page_focus PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# the song bars' band levels from synthetic tones and silence
island_test(tst_spectrum ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/spectrum.cpp)
target_include_directories(tst_spectrum PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
