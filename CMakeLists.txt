# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-db2 LANGUAGES CXX)

find_package(WarcraftXL 1.3 CONFIG REQUIRED)

# The table decoders and declared tables: no client code, so the tests link them directly.
file(GLOB WXL_DB2_DECODE_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/decode/*.cpp")
list(APPEND WXL_DB2_DECODE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/table/Db2Table.cpp")
add_library(wxl-db2-decode STATIC ${WXL_DB2_DECODE_SRC})
target_include_directories(wxl-db2-decode PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
set_target_properties(wxl-db2-decode PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

file(GLOB_RECURSE WXL_DB2_SRC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM WXL_DB2_SRC ${WXL_DB2_DECODE_SRC})
wxl_add_extension(wxl-db2
    SOURCES ${WXL_DB2_SRC}
    MANIFEST wxl.json
    LINK WarcraftXL::game wxl-db2-decode)

enable_testing()
wxl_add_load_test(wxl-db2)

add_executable(wxl-db2-decode-test tests/DecodeTest.cpp)
target_link_libraries(wxl-db2-decode-test PRIVATE wxl-db2-decode)
set_target_properties(wxl-db2-decode-test PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_test(NAME wxl-db2-decode COMMAND wxl-db2-decode-test)

add_executable(wxl-db2-string-test tests/StringTest.cpp)
target_link_libraries(wxl-db2-string-test PRIVATE wxl-db2-decode)
set_target_properties(wxl-db2-string-test PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_test(NAME wxl-db2-string COMMAND wxl-db2-string-test)
