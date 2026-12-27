# rsr200_control: the RSR200 control panel in a window of its own (no browser).
# Uses the system's web view through the webview library (MIT,
# github.com/webview/webview), fetched at configure time:
#   Windows: WebView2 (in Windows 10 and 11; the SDK headers come from NuGet)
#   Linux:   GTK 3 + WebKitGTK 4.1 (apt install libgtk-3-dev libwebkit2gtk-4.1-dev)
#   macOS:   WKWebView (part of the system)
#
#   cmake -S apps/rsr200_control -B build-panel
#   cmake --build build-panel --config Release
cmake_minimum_required(VERSION 3.16)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/SuiteVersion.cmake")
project(rsr200_control VERSION ${SUITE_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/SuiteWebview.cmake") # the web view library

if(WIN32)
    add_executable(rsr200_control WIN32 main.cpp rsr200_control.rc) # rc: the antenna icon
else()
    add_executable(rsr200_control main.cpp)
endif()
suite_window_program(rsr200_control "RSR200 Control" "${CMAKE_CURRENT_SOURCE_DIR}/rsr200_control.ico")
if(WIN32)
    target_link_libraries(rsr200_control PRIVATE ws2_32)
    if(MINGW)
        target_link_options(rsr200_control PRIVATE -static)
    endif()
endif()
