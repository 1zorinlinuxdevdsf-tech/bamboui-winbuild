# BamboUI dependencies
# ─ GLFW (window) · HarfBuzz + FreeType (text) · Dawn (WebGPU)
find_package(PkgConfig REQUIRED)

# GLFW and HarfBuzz are compiled static into libbamboo.so so the shipped
# library does not depend on other .so files. See BambooVendored.cmake.
include(cmake/BambooVendored.cmake)
if(TARGET glfw)
    add_library(PkgConfig::GLFW3 ALIAS glfw)
    set(GLFW3_FOUND TRUE)
else()
    # Prefer a vendored/newer GLFW (third_party/glfw) when present, so the build
    # uses an up-to-date GLFW even on distros shipping an older one.
    set(_glfw_vendored "${CMAKE_CURRENT_SOURCE_DIR}/third_party/glfw")
    if(EXISTS "${_glfw_vendored}/lib/cmake/glfw3/glfw3Config.cmake")
        list(PREPEND CMAKE_PREFIX_PATH "${_glfw_vendored}")
        find_package(glfw3 3.4 CONFIG REQUIRED)
        add_library(PkgConfig::GLFW3 ALIAS glfw)
        set(GLFW3_FOUND TRUE)
    else()
        pkg_check_modules(GLFW3 REQUIRED IMPORTED_TARGET glfw3)
    endif()
endif()
if(NOT TARGET BambooVendored::harfbuzz)
    pkg_check_modules(HARFBUZZ REQUIRED IMPORTED_TARGET harfbuzz)
endif()
pkg_check_modules(FREETYPE2 REQUIRED IMPORTED_TARGET freetype2)
# Unicode segmentation (graphemes, line-break opportunities, bidi).
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)
# Optional raster formats beyond stb_image's built-in set.
# The embedded web pages (Discord's login, captchas): the system's own webview.
pkg_check_modules(WEBKIT2GTK QUIET IMPORTED_TARGET webkit2gtk-4.1)
pkg_check_modules(GTK3 QUIET IMPORTED_TARGET gtk+-3.0)
pkg_check_modules(WEBP QUIET IMPORTED_TARGET libwebp)
pkg_check_modules(TIFF QUIET IMPORTED_TARGET libtiff-4)
find_package(Threads REQUIRED)

# ── Dawn (WebGPU) ───────────────────────────────────────────────────────────
# BAMBOO_DAWN_MODE:
#   local    → third_party/dawn (default, vendored/prebuilt)
#   system   → find_package(Dawn)
#   download → fetch the pinned prebuilt release if missing
set(BAMBOO_DAWN_MODE "local" CACHE STRING "Dawn source: local | system | download")
set(BAMBOO_DAWN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dawn" CACHE PATH "Dawn root")
set(BAMBOO_DAWN_TAG "v20261104.212356" CACHE STRING "Dawn release tag")
set(BAMBOO_DAWN_URL
    "https://github.com/google/dawn/releases/download/${BAMBOO_DAWN_TAG}/Dawn-5d740418dea3c204d82fc369305bd5f8c76f1d49-ubuntu-latest-Release.tar.gz"
    CACHE STRING "Dawn prebuilt URL")

if(BAMBOO_DAWN_MODE STREQUAL "local" AND NOT EXISTS "${BAMBOO_DAWN_ROOT}/include/dawn/webgpu_cpp.h")
    message(STATUS "Dawn not found in third_party, downloading prebuilt release…")
    set(BAMBOO_DAWN_MODE "download" CACHE STRING "" FORCE)
endif()

if(BAMBOO_DAWN_MODE STREQUAL "download" AND NOT EXISTS "${BAMBOO_DAWN_ROOT}/include/dawn/webgpu_cpp.h")
    set(_archive "${CMAKE_CURRENT_BINARY_DIR}/dawn-prebuilt.tar.gz")
    file(DOWNLOAD "${BAMBOO_DAWN_URL}" "${_archive}" SHOW_PROGRESS TIMEOUT 900)
    file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/dawn-extract")
    file(GLOB _dawn_dirs "${CMAKE_CURRENT_BINARY_DIR}/dawn-extract/Dawn-*")
    list(GET _dawn_dirs 0 _dawn_dir)
    file(MAKE_DIRECTORY "${BAMBOO_DAWN_ROOT}")
    file(COPY "${_dawn_dir}/" DESTINATION "${BAMBOO_DAWN_ROOT}")
endif()

add_library(bamboo_dawn INTERFACE)

if(BAMBOO_DAWN_MODE STREQUAL "system")
    find_package(Dawn CONFIG REQUIRED)
    target_link_libraries(bamboo_dawn INTERFACE dawn::webgpu_dawn)
else()
    set(_dawn_cmake "${BAMBOO_DAWN_ROOT}/lib64/cmake/Dawn")
    if(NOT EXISTS "${_dawn_cmake}/DawnConfig.cmake")
        set(_dawn_cmake "${BAMBOO_DAWN_ROOT}/lib/cmake/Dawn")
    endif()
    if(NOT EXISTS "${_dawn_cmake}/DawnConfig.cmake")
        message(FATAL_ERROR "Dawn config not found under ${BAMBOO_DAWN_ROOT}")
    endif()
    find_package(Dawn CONFIG REQUIRED PATHS "${_dawn_cmake}" NO_DEFAULT_PATH)
    target_link_libraries(bamboo_dawn INTERFACE dawn::webgpu_dawn)
    message(STATUS "Dawn: ${BAMBOO_DAWN_ROOT}")
endif()

# The Dawn config carries MSVC consumer link flags (-ignore:4221 and
# .lib names) that non-MSVC toolchains (MinGW) reject or cannot resolve.
# Swap in the MinGW equivalents for the Windows system libraries Dawn
# needs (the genex soup also guards Darwin/Unix libs behind platform
# checks that do not survive a cross configure).
if(NOT MSVC AND NOT CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC" AND WIN32 AND TARGET dawn::webgpu_dawn)
    set_property(TARGET dawn::webgpu_dawn PROPERTY INTERFACE_LINK_OPTIONS "")
    set_property(TARGET dawn::webgpu_dawn PROPERTY INTERFACE_LINK_LIBRARIES
        "dawn::dawn_public_config;Threads::Threads;user32;advapi32;bcrypt;dbghelp;dxguid;d3d12;dxgi;ole32")
endif()
