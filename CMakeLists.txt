cmake_minimum_required(VERSION 3.16)
project(deepin-topbar VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Qml Quick Test WaylandClient)
# Provides the Qt6::qtwaylandscanner imported executable.
find_package(Qt6 QUIET COMPONENTS WaylandScannerTools)
find_package(DDEShell REQUIRED)
find_package(Dtk6 REQUIRED COMPONENTS Core DConfig)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11 xrandr)
pkg_check_modules(XTST REQUIRED IMPORTED_TARGET xtst)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)

# Vendor wlr foreign-toplevel protocol for the Wayland (Treeland) backend.
# Two generator passes, run at configure time (build-time custom commands
# race AUTOMOC, which scans these headers before they exist):
#  - wayland-scanner emits the C protocol code (wl_interface symbols, enums)
#  - qtwaylandscanner emits QObject-free C++ wrapper classes; their events are
#    dispatched through QWaylandClientExtension on Qt's own registry/queue
pkg_get_variable(WAYLAND_SCANNER wayland-scanner wayland_scanner)
get_target_property(QT_WAYLAND_SCANNER Qt6::qtwaylandscanner LOCATION)
set(WLR_FOREIGN_TOPLEVEL_XML
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-foreign-toplevel-management-unstable-v1.xml)
set(WLR_FOREIGN_TOPLEVEL_HEADER
    ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-management-unstable-v1-client-protocol.h)
set(WLR_FOREIGN_TOPLEVEL_CODE
    ${CMAKE_CURRENT_BINARY_DIR}/wayland-wlr-foreign-toplevel-management-unstable-v1-protocol.c)
set(WLR_FOREIGN_TOPLEVEL_QT_HEADER
    ${CMAKE_CURRENT_BINARY_DIR}/qwayland-wlr-foreign-toplevel-management-unstable-v1.h)
set(WLR_FOREIGN_TOPLEVEL_QT_CODE
    ${CMAKE_CURRENT_BINARY_DIR}/qwayland-wlr-foreign-toplevel-management-unstable-v1.cpp)
execute_process(COMMAND ${WAYLAND_SCANNER} client-header
    ${WLR_FOREIGN_TOPLEVEL_XML} ${WLR_FOREIGN_TOPLEVEL_HEADER}
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${WAYLAND_SCANNER} private-code
    ${WLR_FOREIGN_TOPLEVEL_XML} ${WLR_FOREIGN_TOPLEVEL_CODE}
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${QT_WAYLAND_SCANNER} client-header
    ${WLR_FOREIGN_TOPLEVEL_XML}
    OUTPUT_FILE ${WLR_FOREIGN_TOPLEVEL_QT_HEADER}
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${QT_WAYLAND_SCANNER} client-code
    ${WLR_FOREIGN_TOPLEVEL_XML}
    OUTPUT_FILE ${WLR_FOREIGN_TOPLEVEL_QT_CODE}
    COMMAND_ERROR_IS_FATAL ANY)

add_library(dde-topbar SHARED
    src/topbarpanel.h
    src/topbarpanel.cpp
    src/lunarcalendar.h
    src/lunarcalendar.cpp
    src/systemactions.h
    src/systemactions.cpp
    src/windowtracker.h
    src/x11windowtracker.h
    src/x11windowtracker.cpp
    src/wlwindowtracker.h
    src/wlwindowtracker.cpp
    src/wallpaperglass.h
    src/wallpaperglass.cpp
    src/appidentity.h
    src/appidentity.cpp
    src/chromesessionparser.h
    src/chromesessionparser.cpp
    src/chrometabprovider.h
    src/chrometabprovider.cpp
    src/chromeshortcutplanner.h
    src/systemstatus.h
    src/systemstatus.cpp
    src/statusnotifierclient.h
    src/statusnotifierclient.cpp
    src/x11screenmetrics.h
    src/x11screenmetrics.cpp
    ${WLR_FOREIGN_TOPLEVEL_HEADER}
    ${WLR_FOREIGN_TOPLEVEL_CODE}
    ${WLR_FOREIGN_TOPLEVEL_QT_HEADER}
    ${WLR_FOREIGN_TOPLEVEL_QT_CODE}
)

list(GET Qt6Gui_INCLUDE_DIRS 0 QT_GUI_INCLUDE_DIR)
get_filename_component(QT_INCLUDE_BASE "${QT_GUI_INCLUDE_DIR}/.." ABSOLUTE)
set(QT_GUI_VERSIONED_INCLUDE "${QT_INCLUDE_BASE}/QtGui/${Qt6Gui_VERSION}/QtGui")
target_include_directories(dde-topbar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
    # Qt6 qpa headers (QPlatformNativeInterface) live in the versioned
    # QtGui directory shipped by qt6-base-private-dev.
    ${QT_GUI_VERSIONED_INCLUDE}
)

set(DEEPIN_TOPBAR_PACKAGE_VERSION "1.2")
set(DEEPIN_TOPBAR_DISPLAY_VERSION "1.2")

target_compile_definitions(dde-topbar PRIVATE
    DEEPIN_TOPBAR_VERSION="${DEEPIN_TOPBAR_DISPLAY_VERSION}"
)

target_link_libraries(dde-topbar PRIVATE
    Dde::Shell
    Dtk6::Core
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    PkgConfig::XCB
    PkgConfig::X11
    PkgConfig::XTST
    PkgConfig::WAYLAND_CLIENT
    PkgConfig::GIO
    Qt6::WaylandClient
)

dtk_add_config_meta_files(
    APPID "org.deepin.dde.shell"
    FILES configs/org.deepin.ds.topbar.json
)

ds_install_package(PACKAGE org.deepin.ds.topbar TARGET dde-topbar)

include(CTest)
if(BUILD_TESTING)
    add_executable(test-lunarcalendar
        tests/test_lunarcalendar.cpp
        src/lunarcalendar.cpp
        src/lunarcalendar.h
    )
    target_include_directories(test-lunarcalendar PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-lunarcalendar PRIVATE Qt6::Core)
    add_test(NAME lunarcalendar COMMAND test-lunarcalendar)

    add_executable(test-chromesessionparser
        tests/test_chromesessionparser.cpp
        src/chromesessionparser.cpp
        src/chromesessionparser.h
    )
    target_include_directories(test-chromesessionparser PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-chromesessionparser PRIVATE Qt6::Core)
    add_test(NAME chromesessionparser COMMAND test-chromesessionparser)

    add_executable(test-chromeshortcut
        tests/test_chromeshortcut.cpp
        src/chromeshortcutplanner.h
    )
    target_include_directories(test-chromeshortcut PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-chromeshortcut PRIVATE Qt6::Core)
    add_test(NAME chromeshortcut COMMAND test-chromeshortcut)

    add_executable(test-x11screenmetrics
        tests/test_x11screenmetrics.cpp
        src/x11screenmetrics.cpp
        src/x11screenmetrics.h
    )
    target_include_directories(test-x11screenmetrics PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-x11screenmetrics PRIVATE
        Qt6::Gui
        PkgConfig::X11
    )
    add_test(NAME x11screenmetrics COMMAND test-x11screenmetrics)

    add_executable(test-appidentity
        tests/test_appidentity.cpp
        src/appidentity.cpp
        src/appidentity.h
    )
    target_include_directories(test-appidentity PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-appidentity PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME appidentity COMMAND test-appidentity)
endif()

# ---------------------------------------------------------------------------
# Liquid-glass shader packages (qsb)
#
# Qt 6 ShaderEffect consumes pre-compiled .qsb files, not inline GLSL. Bake
# package/GlassBar.vert/.frag at configure time (must run after
# ds_install_package staging above so the generated files land in
# build/packages/org.deepin.ds.topbar and the deb install set).
#
# qsb ships in the qt6-shader-baker package; probe the usual system location
# first, then a private user install (~/.local/lib/qt6-qsb/qsb).
# ---------------------------------------------------------------------------
find_program(QSB_TOOL qsb HINTS
    /usr/lib/qt6/bin
    "$ENV{HOME}/.local/lib/qt6-qsb"
)
if(QSB_TOOL)
    message(STATUS "qsb shader baker: ${QSB_TOOL}")
    foreach(glass_shader GlassBar.vert GlassBar.frag)
        set(_qsb_src "${CMAKE_CURRENT_SOURCE_DIR}/package/${glass_shader}")
        set(_qsb_out "${CMAKE_CURRENT_SOURCE_DIR}/package/${glass_shader}.qsb")
        message(STATUS "Baking ${_qsb_out}")
        execute_process(
            COMMAND "${QSB_TOOL}" --glsl "100 es,120,330" --hlsl 50 --msl 12
                    "${_qsb_src}" -o "${_qsb_out}"
            RESULT_VARIABLE _qsb_rc
        )
        if(NOT _qsb_rc EQUAL 0)
            message(FATAL_ERROR "qsb failed for ${glass_shader} (rc=${_qsb_rc})")
        endif()
    endforeach()
else()
    message(FATAL_ERROR
        "qsb not found: install qt6-shader-baker (or drop the binary in "
        "~/.local/lib/qt6-qsb/qsb) — GlassBar.qml needs the baked .qsb files")
endif()
