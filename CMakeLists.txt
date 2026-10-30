# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-db2 LANGUAGES CXX)

find_package(WarcraftXL 1.3 CONFIG REQUIRED)

file(GLOB_RECURSE WXL_DB2_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
wxl_add_extension(wxl-db2
    SOURCES ${WXL_DB2_SRC}
    MANIFEST wxl.json
    LINK WarcraftXL::game)
target_include_directories(wxl-db2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

enable_testing()
wxl_add_load_test(wxl-db2)
