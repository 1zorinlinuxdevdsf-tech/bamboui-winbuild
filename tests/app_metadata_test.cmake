# Copyright 2026 BamboUI Contributors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

# CTest script: exercises bamboo_iconpack CLI, CMake-generated artifacts,
# cmake --install, BambooInstallUser.cmake, BambooAppDir.cmake and the
# configure-time manifest validation through a tiny fixture project.

if(NOT DEFINED TOOL OR TOOL STREQUAL "")
    message(FATAL_ERROR "app_metadata_test: TOOL is required")
endif()
if(NOT DEFINED SOURCE_DIR OR SOURCE_DIR STREQUAL "")
    message(FATAL_ERROR "app_metadata_test: SOURCE_DIR is required")
endif()
if(NOT DEFINED BINARY_DIR OR BINARY_DIR STREQUAL "")
    message(FATAL_ERROR "app_metadata_test: BINARY_DIR is required")
endif()

set(work "${BINARY_DIR}/test_appmeta")
file(REMOVE_RECURSE "${work}")
file(MAKE_DIRECTORY "${work}")

set(manifest "${SOURCE_DIR}/examples/icon_probe/assets/app.bamboo.json")
if(NOT EXISTS "${manifest}")
    message(FATAL_ERROR "app_metadata_test: missing ${manifest}")
endif()

function(require_file path label)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "app_metadata_test: missing ${label}: ${path}")
    endif()
endfunction()

function(require_contains path needle label)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "app_metadata_test: missing ${label}: ${path}")
    endif()
    file(READ "${path}" content)
    string(FIND "${content}" "${needle}" pos)
    if(pos LESS 0)
        message(FATAL_ERROR "app_metadata_test: ${label} lacks '${needle}' in ${path}")
    endif()
endfunction()

# ── CLI validate ────────────────────────────────────────────────────────────
execute_process(
    COMMAND "${TOOL}" validate --manifest "${manifest}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: validate failed: ${out}${err}")
endif()
string(FIND "${out}" "valid: dev.bamboui.IconProbe" pos)
if(pos LESS 0)
    message(FATAL_ERROR "app_metadata_test: validate output unexpected: ${out}")
endif()

file(WRITE "${work}/bad.json"
    "{\"id\":\"bad\",\"name\":\"X\",\"comment\":\"c\",\"icon\":{\"master\":\"i.png\"}}")
execute_process(
    COMMAND "${TOOL}" validate --manifest "${work}/bad.json"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: invalid manifest unexpectedly validated")
endif()
if(NOT err MATCHES "id")
    message(FATAL_ERROR "app_metadata_test: invalid manifest error unclear: ${err}")
endif()

# ── CLI generate ────────────────────────────────────────────────────────────
set(stage "${work}/stage")
set(gen_cpp "${work}/gen/app_identity.generated.cpp")
set(gen_hpp "${work}/gen/app_identity.generated.hpp")
execute_process(
    COMMAND "${TOOL}" generate --manifest "${manifest}" --staging "${stage}"
            --generated-cpp "${gen_cpp}" --generated-header "${gen_hpp}"
            --exec custom-exec
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: generate failed: ${out}${err}")
endif()

require_contains("${stage}/share/applications/dev.bamboui.IconProbe.desktop"
    "Exec=custom-exec %F" "staged desktop exec override")
require_contains("${stage}/share/applications/dev.bamboui.IconProbe.desktop"
    "StartupWMClass=IconProbe" "staged desktop StartupWMClass")
require_contains("${stage}/share/applications/dev.bamboui.IconProbe.desktop"
    "Icon=dev.bamboui.IconProbe" "staged desktop Icon")
require_contains("${stage}/share/applications/dev.bamboui.IconProbe.desktop"
    "[Desktop Action toggle-icon]" "staged desktop action")
require_contains("${stage}/share/metainfo/dev.bamboui.IconProbe.metainfo.xml"
    "<id>dev.bamboui.IconProbe</id>" "staged metainfo")
foreach(size 16 24 32 48 64 128 256)
    require_file("${stage}/share/icons/hicolor/${size}x${size}/apps/dev.bamboui.IconProbe.png"
                 "staged ${size} png")
endforeach()
require_file("${stage}/share/icons/hicolor/scalable/apps/dev.bamboui.IconProbe.svg"
             "staged scalable svg")
require_file("${stage}/share/icons/hicolor/symbolic/apps/dev.bamboui.IconProbe-symbolic.svg"
             "staged symbolic svg")
require_file("${stage}/icon.ico" "staged icon.ico")
require_file("${stage}/icon.icns" "staged icon.icns")
require_file("${stage}/win32/app.rc" "staged app.rc")
require_contains("${stage}/win32/app.rc" "1 ICON \"icon.ico\"" "staged rc icon")
require_contains("${stage}/Info.plist" "dev.bamboui.IconProbe" "staged Info.plist")
require_file("${stage}/packaging/flatpak/dev.bamboui.IconProbe.yml" "flatpak recipe")
require_file("${stage}/packaging/snap/snapcraft.yaml" "snap recipe")
require_file("${stage}/packaging/snap/gui/dev.bamboui.IconProbe.desktop" "snap gui desktop")
require_file("${stage}/packaging/snap/gui/dev.bamboui.IconProbe.png" "snap gui icon")
require_contains("${gen_hpp}" "kAppId = \"dev.bamboui.IconProbe\"" "generated header")
require_contains("${gen_cpp}" "build_generated_identity" "generated cpp")
require_contains("${gen_cpp}" "set_embedded_app_identity" "generated registry")

# Invalid generate fails with a clear error.
file(WRITE "${work}/bad_icon.json"
    "{\"id\":\"com.example.Bad\",\"name\":\"Bad\",\"comment\":\"c\",\"icon\":{\"master\":\"missing.png\"}}")
execute_process(
    COMMAND "${TOOL}" generate --manifest "${work}/bad_icon.json" --staging "${work}/badstage"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: invalid manifest generated artifacts")
endif()
if(NOT err MATCHES "not found")
    message(FATAL_ERROR "app_metadata_test: invalid generate error unclear: ${err}")
endif()

# ── CMake configure-time validation (fixture subproject) ────────────────────
set(fixture "${work}/fixture")
file(MAKE_DIRECTORY "${fixture}")
file(WRITE "${fixture}/main.cpp" "int main() { return 0; }\n")
file(WRITE "${fixture}/bad.json"
    "{\"id\":\"com.example.Bad.desktop\",\"name\":\"Bad\",\"comment\":\"c\",\"icon\":{\"master\":\"missing.png\"}}\n")
file(WRITE "${fixture}/CMakeLists.txt"
    "cmake_minimum_required(VERSION 3.22)\n"
    "project(bamboo_meta_fixture CXX)\n"
    "set(CMAKE_CXX_STANDARD 20)\n"
    "include(\"${SOURCE_DIR}/cmake/BambooAppMetadata.cmake\")\n"
    "add_executable(dummy main.cpp)\n"
    "bamboo_app_metadata(dummy MANIFEST \"${fixture}/bad.json\")\n")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${fixture}" -B "${fixture}/build"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: configure accepted invalid manifest")
endif()
set(configure_log "${out}\n${err}")
string(FIND "${configure_log}" "bamboo_app_metadata(dummy)" cpos)
if(cpos LESS 0)
    message(FATAL_ERROR "app_metadata_test: configure error lacks target/manifest context: ${configure_log}")
endif()

# ── cmake --install installs metadata to the standard prefix ────────────────
set(prefix "${work}/prefix")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${BINARY_DIR}" --prefix "${prefix}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: cmake --install failed: ${out}${err}")
endif()
require_contains("${prefix}/share/applications/dev.bamboui.IconProbe.desktop"
    "Name=IconProbe" "installed desktop")
require_file("${prefix}/share/icons/hicolor/256x256/apps/dev.bamboui.IconProbe.png"
             "installed png")
require_file("${prefix}/share/icons/hicolor/scalable/apps/dev.bamboui.IconProbe.svg"
             "installed svg")
require_file("${prefix}/share/metainfo/dev.bamboui.IconProbe.metainfo.xml"
             "installed metainfo")

# ── BambooInstallUser.cmake (XDG_DATA_HOME, no root) ────────────────────────
set(user_home "${work}/userdata")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "XDG_DATA_HOME=${user_home}"
            "${CMAKE_COMMAND}"
            "-DTOOL=${TOOL}"
            "-DENTRIES=${manifest}|user-exec@@"
            -P "${SOURCE_DIR}/cmake/BambooInstallUser.cmake"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: install-user script failed: ${out}${err}")
endif()
require_contains("${user_home}/applications/dev.bamboui.IconProbe.desktop"
    "Exec=user-exec %F" "install-user desktop exec")
require_contains("${user_home}/applications/dev.bamboui.IconProbe.desktop"
    "X-Bamboo-Managed=true" "install-user desktop marker")
require_file("${user_home}/icons/hicolor/48x48/apps/dev.bamboui.IconProbe.png"
             "install-user png")
execute_process(
    COMMAND "${TOOL}" remove-user --app-id dev.bamboui.IconProbe
            --xdg-data-home "${user_home}" --no-cache
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: remove-user failed: ${out}${err}")
endif()
if(EXISTS "${user_home}/applications/dev.bamboui.IconProbe.desktop")
    message(FATAL_ERROR "app_metadata_test: remove-user left desktop file behind")
endif()

# ── AppImage AppDir layout helper ───────────────────────────────────────────
set(appdir "${work}/AppDir")
execute_process(
    COMMAND "${CMAKE_COMMAND}"
            "-DSTAGING=${stage}"
            "-DOUTPUT_DIR=${appdir}"
            "-DMANIFEST=${manifest}"
            "-DEXECUTABLE=/bin/true"
            -P "${SOURCE_DIR}/cmake/BambooAppDir.cmake"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "app_metadata_test: AppDir script failed: ${out}${err}")
endif()
require_contains("${appdir}/dev.bamboui.IconProbe.desktop" "Name=IconProbe"
    "AppDir root desktop")
require_file("${appdir}/dev.bamboui.IconProbe.png" "AppDir root icon")
require_file("${appdir}/.DirIcon" "AppDir .DirIcon")
require_file("${appdir}/AppRun" "AppDir AppRun")
require_contains("${appdir}/AppRun" "usr/bin/bamboo_icon_probe_example" "AppDir AppRun exec")
require_file("${appdir}/usr/bin/bamboo_icon_probe_example" "AppDir copied executable")
require_file("${appdir}/usr/share/applications/dev.bamboui.IconProbe.desktop"
             "AppDir usr desktop")
require_file("${appdir}/usr/share/icons/hicolor/256x256/apps/dev.bamboui.IconProbe.png"
             "AppDir usr icon")
require_file("${appdir}/usr/share/metainfo/dev.bamboui.IconProbe.metainfo.xml"
             "AppDir usr metainfo")

message(STATUS "app_metadata_test: all checks passed")
