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
