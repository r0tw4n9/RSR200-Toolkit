# SUITE_VERSION ("0.8.0") from driver/src/Version.hpp, the one place of the version.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../driver/src/Version.hpp" _suite_version REGEX "define RSR200_VERSION \"")
string(REGEX REPLACE ".*\"([0-9.]+)\".*" "\\1" SUITE_VERSION "${_suite_version}")
