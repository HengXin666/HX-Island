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
