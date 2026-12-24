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

# Script mode: builds an AppImage AppDir metadata layout from the staging
# directory produced by bamboo_iconpack.
#
#   cmake -DSTAGING=... -DOUTPUT_DIR=... -DMANIFEST=... [-DEXECUTABLE=...] \
#         -P cmake/BambooAppDir.cmake

foreach(required STAGING OUTPUT_DIR MANIFEST)
    if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "BambooAppDir: ${required} is required")
    endif()
endforeach()

if(NOT EXISTS "${MANIFEST}")
    message(FATAL_ERROR "BambooAppDir: manifest not found: ${MANIFEST}")
endif()
file(READ "${MANIFEST}" raw)
string(JSON app_id ERROR_VARIABLE err GET "${raw}" "id")
if(err OR app_id STREQUAL "")
    message(FATAL_ERROR "BambooAppDir: invalid manifest id: ${err}")
endif()
string(JSON icon ERROR_VARIABLE ierr GET "${raw}" "icon")
string(JSON icon_override ERROR_VARIABLE oerr GET "${icon}" "name")
if(oerr OR icon_override STREQUAL "")
    set(icon_name "${app_id}")
else()
    set(icon_name "${icon_override}")
endif()
string(JSON exec_name ERROR_VARIABLE eerr GET "${raw}" "exec")
if(eerr OR exec_name STREQUAL "")
    string(JSON app_name ERROR_VARIABLE nerr GET "${raw}" "name")
    set(exec_name "${app_name}")
endif()

set(desktop_file "${STAGING}/share/applications/${app_id}.desktop")
set(metainfo_file "${STAGING}/share/metainfo/${app_id}.metainfo.xml")
if(NOT EXISTS "${desktop_file}")
    message(FATAL_ERROR "BambooAppDir: missing generated desktop entry: ${desktop_file}")
endif()

file(MAKE_DIRECTORY
    "${OUTPUT_DIR}/usr/share/applications"
    "${OUTPUT_DIR}/usr/share/metainfo"
    "${OUTPUT_DIR}/usr/share/icons"
    "${OUTPUT_DIR}/usr/bin")

file(COPY_FILE "${desktop_file}" "${OUTPUT_DIR}/${app_id}.desktop" ONLY_IF_DIFFERENT)
file(COPY_FILE "${desktop_file}" "${OUTPUT_DIR}/usr/share/applications/${app_id}.desktop" ONLY_IF_DIFFERENT)
if(EXISTS "${metainfo_file}")
    file(COPY_FILE "${metainfo_file}" "${OUTPUT_DIR}/usr/share/metainfo/${app_id}.metainfo.xml" ONLY_IF_DIFFERENT)
endif()
if(EXISTS "${STAGING}/share/icons/hicolor")
    file(COPY "${STAGING}/share/icons/hicolor" DESTINATION "${OUTPUT_DIR}/usr/share/icons")
endif()

# Pick the largest generated hicolor PNG for the AppDir root icon + .DirIcon.
set(best_png "")
set(best_size 0)
file(GLOB_RECURSE png_candidates "${STAGING}/share/icons/hicolor/*/apps/${icon_name}.png")
foreach(png IN LISTS png_candidates)
    if(png MATCHES "/([0-9]+)x([0-9]+)/apps/")
        math(EXPR size "${CMAKE_MATCH_1} * ${CMAKE_MATCH_2}")
        if(size GREATER best_size)
            set(best_size ${size})
            set(best_png "${png}")
        endif()
    endif()
endforeach()
if(NOT best_png STREQUAL "")
    file(COPY_FILE "${best_png}" "${OUTPUT_DIR}/${icon_name}.png" ONLY_IF_DIFFERENT)
    file(COPY_FILE "${best_png}" "${OUTPUT_DIR}/.DirIcon" ONLY_IF_DIFFERENT)
else()
    set(svg_file "${STAGING}/share/icons/hicolor/scalable/apps/${icon_name}.svg")
    if(EXISTS "${svg_file}")
        file(COPY_FILE "${svg_file}" "${OUTPUT_DIR}/${icon_name}.svg" ONLY_IF_DIFFERENT)
        file(COPY_FILE "${svg_file}" "${OUTPUT_DIR}/.DirIcon" ONLY_IF_DIFFERENT)
    endif()
endif()

set(exec_basename "${exec_name}")
if(exec_basename MATCHES "([^/]+)$")
    set(exec_basename "${CMAKE_MATCH_1}")
endif()
if(DEFINED EXECUTABLE AND NOT EXECUTABLE STREQUAL "" AND EXISTS "${EXECUTABLE}")
    file(COPY_FILE "${EXECUTABLE}" "${OUTPUT_DIR}/usr/bin/${exec_basename}" ONLY_IF_DIFFERENT)
    file(CHMOD "${OUTPUT_DIR}/usr/bin/${exec_basename}"
         PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    set(apprun_body "#!/bin/sh\nHERE=\"$(dirname \"$(readlink -f \"$0\")\")\"\nexec \"$HERE/usr/bin/${exec_basename}\" \"$@\"\n")
else()
    set(apprun_body "#!/bin/sh\nexec \"${exec_name}\" \"$@\"\n")
endif()
file(WRITE "${OUTPUT_DIR}/AppRun" "${apprun_body}")
file(CHMOD "${OUTPUT_DIR}/AppRun"
     PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
message(STATUS "BambooAppDir: staged ${app_id} in ${OUTPUT_DIR}")
