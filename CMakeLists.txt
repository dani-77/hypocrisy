cmake_minimum_required(VERSION 3.22)
project(hypocrisy VERSION 0.7.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Core DBus Gui Network Qml Quick)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-randr xcb-xfixes)
# Wayland
find_package(LayerShellQt REQUIRED)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
pkg_get_variable(WAYLAND_PROTOCOLS wayland-protocols pkgdatadir)
pkg_get_variable(WAYLAND_SCANNER wayland-scanner wayland_scanner)
include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(hypocrisy src/main.cpp)

set(EXT_WORKSPACE ${WAYLAND_PROTOCOLS}/staging/ext-workspace/ext-workspace-v1.xml)
set(EXT_WORKSPACE_HEADER ${CMAKE_CURRENT_BINARY_DIR}/protocols/ext-workspace-v1-client-protocol.h)
set(EXT_WORKSPACE_CODE ${CMAKE_CURRENT_BINARY_DIR}/protocols/ext-workspace-v1-protocol.c)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/protocols)
add_custom_command(OUTPUT ${EXT_WORKSPACE_HEADER} ${EXT_WORKSPACE_CODE}
    COMMAND ${WAYLAND_SCANNER} client-header ${EXT_WORKSPACE} ${EXT_WORKSPACE_HEADER}
    COMMAND ${WAYLAND_SCANNER} private-code ${EXT_WORKSPACE} ${EXT_WORKSPACE_CODE}
    DEPENDS ${EXT_WORKSPACE}
)
target_sources(hypocrisy PRIVATE ${EXT_WORKSPACE_HEADER} ${EXT_WORKSPACE_CODE})

set_source_files_properties(qml/Colors.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(QML_FILES
    qml/Background.qml
    qml/Bar.qml
    qml/BatteryAlert.qml
    qml/Calculator.js
    qml/Calendar.qml
    qml/Colors.qml
    qml/Dashboard.qml
    qml/Launcher.qml
    qml/LevelSlider.qml
    qml/MediaKeys.qml
    qml/MenuWindow.qml
    qml/MusicPicker.qml
    qml/NotificationBanners.qml
    qml/NotificationCard.qml
    qml/NotificationCenter.qml
    qml/Osd.qml
    qml/SessionMenu.qml
    qml/SettingRow.qml
    qml/SettingSwitch.qml
    qml/SettingsPanel.qml
    qml/Shell.qml
    qml/SoundPanel.qml
    qml/SystemMonitor.qml
    qml/Tray.qml
    qml/TrayMenu.qml
    qml/WallpaperPicker.qml
)
foreach(file ${QML_FILES})
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

# What reads the system itself.
if(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    set(SYSTEM_SOURCES src/freebsd/brightness.cpp src/freebsd/network.cpp
        src/freebsd/soundcard.c src/freebsd/soundcard.h src/freebsd/volume.cpp)
else()
    set(SYSTEM_SOURCES src/brightness.cpp src/network.cpp src/volume.cpp)
endif()

qt_add_qml_module(hypocrisy
    URI Hypocrisy
    VERSION 1.0
    QML_FILES ${QML_FILES}
    SOURCES
        src/albums.cpp src/albums.h
        src/applications.cpp src/applications.h
        src/battery.cpp src/battery.h
        ${SYSTEM_SOURCES}
        src/brightness.h
        src/cmus.cpp src/cmus.h
        src/cmushost.cpp src/cmushost.h
        src/compositor.cpp src/compositor.h
        src/dbusmenu.cpp src/dbusmenu.h
        src/dbusproperties.cpp src/dbusproperties.h
        src/desktopentry.cpp src/desktopentry.h
        src/dock.cpp src/dock.h
        src/extworkspaces.cpp src/extworkspaces.h
        src/iconprovider.cpp src/iconprovider.h
        src/ipc.cpp src/ipc.h
        src/layershell.cpp src/layershell.h
        src/mixer.cpp src/mixer.h
        src/mpris.cpp src/mpris.h
        src/network.h
        src/notifications.cpp src/notifications.h
        src/notificationtext.h
        src/pactlparser.cpp src/pactlparser.h
        src/popupgrab.h
        src/powerprofile.cpp src/powerprofile.h
        src/processes.cpp src/processes.h
        src/pulse.h
        src/rootpixmap.cpp src/rootpixmap.h
        src/session.cpp src/session.h
        src/settings.cpp src/settings.h
        src/systemstats.cpp src/systemstats.h
        src/systemtray.cpp src/systemtray.h
        src/textfold.h
        src/theme.cpp src/theme.h
        src/trayitem.cpp src/trayitem.h
        src/volume.h
        src/wallpaper.cpp src/wallpaper.h
        src/wallpaperprovider.h
        src/weather.cpp src/weather.h
        src/workspaces.cpp src/workspaces.h
)

# The H alone up to 48 pixels: the full logo needs more.
set(ICON_SIZES 16 22 24 32 48 64 128 256)
list(TRANSFORM ICON_SIZES REPLACE "(.+)" "assets/icons/\\1.png" OUTPUT_VARIABLE ICONS)

qt_add_resources(hypocrisy data
    PREFIX /hypocrisy
    FILES
        assets/d77-palette.json
        ${ICONS}
        assets/logo-h.png
        assets/logo.png
        assets/matugen.toml
        scripts/session.sh
)

target_include_directories(hypocrisy PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/protocols)
target_compile_definitions(hypocrisy PRIVATE HYPOCRISY_VERSION="${PROJECT_VERSION}")
target_compile_options(hypocrisy PRIVATE -Wall -Wextra)
target_link_libraries(hypocrisy PRIVATE Qt6::Concurrent Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick PkgConfig::XCB PkgConfig::WAYLAND LayerShellQt::Interface)
if(CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
    # forkpty, and the volume
    target_link_libraries(hypocrisy PRIVATE util mixer)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(desktopentry_test tests/desktopentry_test.cpp src/desktopentry.cpp)
    target_include_directories(desktopentry_test PRIVATE src)
    target_link_libraries(desktopentry_test PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME desktopentry COMMAND desktopentry_test)

    qt_add_executable(pactlparser_test tests/pactlparser_test.cpp src/pactlparser.cpp)
    target_include_directories(pactlparser_test PRIVATE src)
    target_link_libraries(pactlparser_test PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME pactlparser COMMAND pactlparser_test)

    qt_add_executable(notificationtext_test tests/notificationtext_test.cpp)
    target_include_directories(notificationtext_test PRIVATE src)
    target_link_libraries(notificationtext_test PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME notificationtext COMMAND notificationtext_test)

    qt_add_executable(settings_test tests/settings_test.cpp src/settings.cpp src/settings.h)
    target_include_directories(settings_test PRIVATE src)
    target_link_libraries(settings_test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
    add_test(NAME settings COMMAND settings_test)

    qt_add_executable(calculator_test tests/calculator_test.cpp)
    target_compile_definitions(calculator_test PRIVATE QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
    target_link_libraries(calculator_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME calculator COMMAND calculator_test)
endif()

install(TARGETS hypocrisy RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
foreach(size ${ICON_SIZES})
    install(FILES assets/icons/${size}.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
        RENAME hypocrisy.png)
endforeach()
