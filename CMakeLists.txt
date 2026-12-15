cmake_minimum_required(VERSION 3.21)

# Prefer vcpkg when VCPKG_ROOT is available. A caller-supplied toolchain
# always takes precedence.
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    file(TO_CMAKE_PATH "$ENV{VCPKG_ROOT}" PMV_VCPKG_ROOT)
    set(PMV_VCPKG_TOOLCHAIN
        "${PMV_VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    if(EXISTS "${PMV_VCPKG_TOOLCHAIN}")
        set(CMAKE_TOOLCHAIN_FILE "${PMV_VCPKG_TOOLCHAIN}"
            CACHE FILEPATH "vcpkg toolchain file")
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

    add_executable(pmv_library_tests tests/core/test_library.c)
    target_link_libraries(pmv_library_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_library_tests COMMAND pmv_library_tests)

    add_executable(pmv_library_index_tests tests/core/test_library_index.c)
    target_link_libraries(pmv_library_index_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_library_index_tests COMMAND pmv_library_index_tests)

    add_executable(pmv_thumbnail_tests tests/core/test_thumbnail.c)
    target_link_libraries(pmv_thumbnail_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_thumbnail_tests COMMAND pmv_thumbnail_tests)

    add_executable(pmv_viewer_cache_tests tests/core/test_viewer_cache.c)
    target_link_libraries(pmv_viewer_cache_tests PRIVATE PictureMobver::picturemobver)
    add_test(NAME pmv_viewer_cache_tests COMMAND pmv_viewer_cache_tests)
endif()
