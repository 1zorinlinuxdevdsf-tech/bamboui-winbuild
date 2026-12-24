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

# Script mode: cmake -DTOOL=<bamboo_iconpack> -DENTRIES="<manifest>|<exec>@@..." \
#                    -P cmake/BambooInstallUser.cmake
#
# Installs each registered app's desktop entry/icons/metainfo into
# $XDG_DATA_HOME (no root required). Entries are separated by "@@" to stay
# safe when passed through CMake command lists.

if(NOT DEFINED TOOL OR TOOL STREQUAL "")
    message(FATAL_ERROR "BambooInstallUser: TOOL is required")
endif()
if(NOT DEFINED ENTRIES)
    set(ENTRIES "")
endif()

if(ENTRIES STREQUAL "")
    message(STATUS "BambooInstallUser: no app metadata registered")
    return()
endif()

string(REPLACE "@@" ";" entry_list "${ENTRIES}")
foreach(entry IN LISTS entry_list)
    if(entry STREQUAL "")
        continue()
    endif()
    string(FIND "${entry}" "|" sep)
    if(sep LESS 0)
        message(FATAL_ERROR "BambooInstallUser: malformed entry: ${entry}")
    endif()
    string(SUBSTRING "${entry}" 0 ${sep} manifest)
    math(EXPR exec_start "${sep} + 1")
    string(SUBSTRING "${entry}" ${exec_start} -1 exec_override)
    set(cmd "${TOOL}" install-user --manifest "${manifest}")
    if(NOT exec_override STREQUAL "")
        list(APPEND cmd --exec "${exec_override}")
    endif()
    execute_process(COMMAND ${cmd} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "BambooInstallUser: failed for ${manifest}: ${err}")
    endif()
    message(STATUS "BambooInstallUser: ${manifest}: ${out}")
endforeach()
