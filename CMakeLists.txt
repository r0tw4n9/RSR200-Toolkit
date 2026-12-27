# RSR200-Toolkit in one build: rsr200_server, RSR200 Control and, on Linux and macOS, the
# SoapySDR driver.
#
#   cmake -S . -B build -DRSR200_BUILD_TESTS=ON
#   cmake --build build --config Release
#   ctest --test-dir build -C Release
#
# On Windows the drivers must fit each program's own libraries and have their own scripts:
# build-all.ps1, docs/build.md.
cmake_minimum_required(VERSION 3.20)
include(cmake/SuiteVersion.cmake)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the programs run on")
project(rsr200_toolkit VERSION ${SUITE_VERSION} LANGUAGES C CXX)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(RSR200_CONTROL "RSR200 Control, the panel" ON)
option(RSR200_SERVER "rsr200_server, the rtl_tcp server" ON)
option(RSR200_DRIVER "SoapySDR driver, when SoapySDR is installed (not on Windows)" ON)
option(RSR200_BUILD_TESTS "Build the tests against a simulated RSR200" OFF)
if(RSR200_BUILD_TESTS)
    enable_testing()
endif()

if(RSR200_CONTROL)
    add_subdirectory(apps/rsr200_control)
endif()
if(RSR200_SERVER)
    add_subdirectory(apps/rsr200_server)
endif()
if(RSR200_DRIVER AND NOT WIN32)
    find_package(SoapySDR CONFIG QUIET)
    if(SoapySDR_FOUND)
        add_subdirectory(driver)
    else()
        message(STATUS "SoapySDR not found: building without the SoapySDR driver")
    endif()
endif()

if(UNIX AND NOT APPLE)
    install(FILES LICENSE THIRD-PARTY-LICENSES.txt README.md CHANGELOG.md apps/rsr200_server/60-rsr200.rules DESTINATION share/doc/rsr200-toolkit)
endif()
