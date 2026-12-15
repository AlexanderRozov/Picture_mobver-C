cmake_minimum_required(VERSION 3.21)

# Locate vcpkg before project(). A caller-supplied toolchain always wins.
function(pmv_try_vcpkg_root root)
    if(PMV_VCPKG_TOOLCHAIN)
        return()
    endif()
    if(NOT root)
        return()
    endif()
    file(TO_CMAKE_PATH "${root}" root)
    set(_toolchain "${root}/scripts/buildsystems/vcpkg.cmake")
    if(EXISTS "${_toolchain}")
        set(PMV_VCPKG_TOOLCHAIN "${_toolchain}" PARENT_SCOPE)
    endif()
endfunction()

set(PMV_VCPKG_TOOLCHAIN "")
if(DEFINED CMAKE_TOOLCHAIN_FILE AND CMAKE_TOOLCHAIN_FILE AND
   NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    message(WARNING
        "CMAKE_TOOLCHAIN_FILE is set to a missing file:
"
        "  ${CMAKE_TOOLCHAIN_FILE}
"
        "Ignoring it and looking for vcpkg.")
    unset(CMAKE_TOOLCHAIN_FILE CACHE)
    unset(CMAKE_TOOLCHAIN_FILE)
endif()

if(NOT CMAKE_TOOLCHAIN_FILE)
    pmv_try_vcpkg_root("$ENV{VCPKG_ROOT}")
    pmv_try_vcpkg_root("C:/dev/vcpkg")
    if(PMV_VCPKG_TOOLCHAIN)
        set(CMAKE_TOOLCHAIN_FILE "${PMV_VCPKG_TOOLCHAIN}"
            CACHE FILEPATH "vcpkg toolchain file")
    endif()
endif()

project(PictureMobverC VERSION 0.1.0 LANGUAGES C)

include(FetchContent)

# Pin Nuklear to a known upstream revision. It is a C-only, immediate-mode UI.
FetchContent_Declare(nuklear
    GIT_REPOSITORY https://github.com/Immediate-Mode-UI/Nuklear.git
    GIT_TAG acd3ad614309a78fede6b27c6de53ce76bcbd364
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(nuklear)

if(MSVC)
    add_compile_options(/experimental:c11atomics)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

if(WIN32 AND CMAKE_C_COMPILER_ID STREQUAL "GNU" AND
   DEFINED VCPKG_TARGET_TRIPLET AND VCPKG_TARGET_TRIPLET MATCHES "windows$")
    message(FATAL_ERROR
        "This profile uses MinGW with the MSVC vcpkg triplet "
        "'${VCPKG_TARGET_TRIPLET}'.
"
        "In CLion: Settings → Build, Execution, Deployment → Toolchains → "
        "add Visual Studio and assign it to the CMake profile, or choose the "
        "'clion-debug' / 'clion-release' preset.
"
        "Alternatively use the 'clion-mingw-debug' preset "
        "(x64-mingw-dynamic).")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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

if(WIN32)
    add_executable(pmv_desktop WIN32
        src/ui/win32/main.c
        src/ui/nuklear/desktop_ui.c
        src/ui/nuklear/library_gallery.c
        src/library/stb_image_impl.c
    )
    target_include_directories(pmv_desktop PRIVATE
        src/ui/nuklear
        ${nuklear_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
    )
    target_link_libraries(pmv_desktop PRIVATE
        PictureMobver::picturemobver
        comctl32
        gdi32
        opengl32
        shell32
        ole32
    )
    target_compile_definitions(pmv_desktop PRIVATE UNICODE _UNICODE)
    set_target_properties(pmv_desktop PROPERTIES
        OUTPUT_NAME "PictureMobver"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:pmv_desktop>"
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
