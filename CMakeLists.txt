cmake_minimum_required(VERSION 3.20)
project(PictureMobverC VERSION 0.1.0 LANGUAGES C)

find_package(CURL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

option(PMV_BUILD_TESTS "Build PictureMobver C tests" ON)
option(PMV_BUILD_SHARED "Build a shared library" ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(PMV_SOURCES src/core/client.c src/core/status.c
    src/core/provider_registry.c src/core/failure.c src/network/http_client.c
    src/storage/sqlite_queue.c src/storage/sqlite_tags.c)

if(PMV_BUILD_SHARED)
    add_library(picturemobver SHARED ${PMV_SOURCES})
    target_compile_definitions(picturemobver PRIVATE PMV_BUILDING_LIBRARY)
else()
    add_library(picturemobver STATIC ${PMV_SOURCES})
    target_compile_definitions(picturemobver PUBLIC PMV_STATIC)
endif()

target_link_libraries(picturemobver PRIVATE CURL::libcurl SQLite::SQLite3 Threads::Threads)

add_library(PictureMobver::picturemobver ALIAS picturemobver)
target_include_directories(picturemobver PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(MSVC)
    target_compile_options(picturemobver PRIVATE /W4 /WX)
else()
    target_compile_options(picturemobver PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(PMV_BUILD_TESTS)
    enable_testing()
    add_executable(pmv_core_tests tests/core/test_client.c)
    target_link_libraries(pmv_core_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_core_tests COMMAND pmv_core_tests)

    add_executable(pmv_http_tests tests/core/test_http.c)
    target_link_libraries(pmv_http_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_http_tests COMMAND pmv_http_tests)

    add_executable(pmv_queue_tests tests/core/test_queue.c)
    target_link_libraries(pmv_queue_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_queue_tests COMMAND pmv_queue_tests)

    add_executable(pmv_tag_tests tests/core/test_tags.c)
    target_link_libraries(pmv_tag_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_tag_tests COMMAND pmv_tag_tests)
endif()
