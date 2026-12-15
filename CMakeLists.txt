cmake_minimum_required(VERSION 3.20)

# Prefer vcpkg when it is installed, without requiring it for users who
# provide dependencies through their system package manager.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    file(TO_CMAKE_PATH "$ENV{VCPKG_ROOT}" PMV_VCPKG_ROOT)
    set(PMV_VCPKG_TOOLCHAIN
        "${PMV_VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    if(EXISTS "${PMV_VCPKG_TOOLCHAIN}")
        set(CMAKE_TOOLCHAIN_FILE "${PMV_VCPKG_TOOLCHAIN}"
            CACHE STRING " vcpkg toolchain file")
    endif()
endif()

project(PictureMobverC VERSION 0.1.0 LANGUAGES C)

find_package(CURL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

option(PMV_BUILD_TESTS "Build PictureMobver C tests" ON)
option(PMV_BUILD_SHARED "Build a shared library" ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(PMV_SOURCES
    src/core/client.c
    src/core/status.c
    src/core/provider_registry.c
    src/core/failure.c
    src/network/http_client.c
    src/storage/sqlite_queue.c
    src/storage/sqlite_tags.c
    src/library/library.c
    src/library/library_index.c
    src/library/thumbnail_cache.c
    src/library/thumbnail_renderer.c
    src/library/stb_image_impl.c
    src/library/stb_image_write_impl.c
    src/library/viewer_cache.c
)

if(PMV_BUILD_SHARED)
    add_library(picturemobver SHARED ${PMV_SOURCES})
    target_compile_definitions(picturemobver PRIVATE PMV_BUILDING_LIBRARY)
else()
    add_library(picturemobver STATIC ${PMV_SOURCES})
    target_compile_definitions(picturemobver PUBLIC PMV_STATIC)
endif()

target_link_libraries(picturemobver
    PRIVATE
        CURL::libcurl
        SQLite::SQLite3
        OpenSSL::Crypto
        Threads::Threads
)
add_library(PictureMobver::picturemobver ALIAS picturemobver)

target_include_directories(picturemobver
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
)

if(MSVC)
    target_compile_options(picturemobver PRIVATE /W4 /WX)
    set_source_files_properties(
        src/library/stb_image_impl.c
        src/library/stb_image_write_impl.c
        PROPERTIES COMPILE_OPTIONS "/w"
    )
else()
    target_compile_options(picturemobver PRIVATE -Wall -Wextra -Wpedantic -Werror)
    set_source_files_properties(
        src/library/stb_image_impl.c
        src/library/stb_image_write_impl.c
        PROPERTIES COMPILE_OPTIONS "-w"
    )
endif()

if(PMV_BUILD_TESTS)
    enable_testing()

    set(PMV_TESTS
        test_client
        test_http
        test_queue
        test_tags
        test_library
        test_library_index
        test_thumbnail
        test_viewer_cache
    )

    foreach(test_name IN LISTS PMV_TESTS)
        if(test_name STREQUAL "test_client")
            set(test_source tests/core/test_client.c)
            set(test_target pmv_core_tests)
        elseif(test_name STREQUAL "test_http")
            set(test_source tests/core/test_http.c)
            set(test_target pmv_http_tests)
        elseif(test_name STREQUAL "test_queue")
            set(test_source tests/core/test_queue.c)
            set(test_target pmv_queue_tests)
        elseif(test_name STREQUAL "test_tags")
            set(test_source tests/core/test_tags.c)
            set(test_target pmv_tag_tests)
        elseif(test_name STREQUAL "test_library")
            set(test_source tests/core/test_library.c)
            set(test_target pmv_library_tests)
        elseif(test_name STREQUAL "test_library_index")
            set(test_source tests/core/test_library_index.c)
            set(test_target pmv_library_index_tests)
        elseif(test_name STREQUAL "test_thumbnail")
            set(test_source tests/core/test_thumbnail.c)
            set(test_target pmv_thumbnail_tests)
        elseif(test_name STREQUAL "test_viewer_cache")
            set(test_source tests/core/test_viewer_cache.c)
            set(test_target pmv_viewer_cache_tests)
        endif()

        add_executable(${test_target} ${test_source})
        target_link_libraries(${test_target} PRIVATE PictureMobver::picturemobver)
        add_test(NAME ${test_target} COMMAND ${test_target})
    endforeach()
endif()
