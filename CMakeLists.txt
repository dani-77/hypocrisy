cmake_minimum_required(VERSION 3.22)
project(hypocrisy VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(hypocrisy src/main.cpp)

set_source_files_properties(qml/Colors.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(QML_FILES qml/Bar.qml qml/Colors.qml qml/Shell.qml)
foreach(file ${QML_FILES})
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

qt_add_qml_module(hypocrisy
    URI Hypocrisy
    VERSION 1.0
    QML_FILES ${QML_FILES}
    SOURCES
        src/systemstats.cpp src/systemstats.h
        src/volume.cpp src/volume.h
        src/workspaces.cpp src/workspaces.h
)

target_include_directories(hypocrisy PRIVATE src)
target_compile_definitions(hypocrisy PRIVATE HYPOCRISY_VERSION="${PROJECT_VERSION}")
target_compile_options(hypocrisy PRIVATE -Wall -Wextra)
target_link_libraries(hypocrisy PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick PkgConfig::XCB)

install(TARGETS hypocrisy RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
