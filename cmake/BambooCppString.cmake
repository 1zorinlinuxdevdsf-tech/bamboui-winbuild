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

# Emits a C++ string literal for embedded text assets.
#
# GCC/Clang accept a single raw string longer than MSVC's per-literal limit
# (shaders are 6-25 KB). On native Windows the content is split at newline
# boundaries into adjacent raw string literals (implicitly concatenated by
# C++); on every other host the original single literal is emitted unchanged.
function(bamboo_embed_cpp_string out_var content delimiter)
    if(NOT BAMBOO_NATIVE_WINDOWS)
        set(${out_var} "R\"${delimiter}(${content})${delimiter}\"" PARENT_SCOPE)
        return()
    endif()

    set(_literal "")
    set(_chunk "")
    set(_pos 0)
    string(LENGTH "${content}" _len)
    while(_pos LESS _len)
        string(SUBSTRING "${content}" ${_pos} -1 _rest)
        string(FIND "${_rest}" "\n" _nl)
        if(_nl EQUAL -1)
            set(_take "${_rest}")
            string(LENGTH "${_take}" _advance)
        else()
            math(EXPR _advance "${_nl} + 1")
            string(SUBSTRING "${_rest}" 0 ${_advance} _take)
        endif()
        string(LENGTH "${_take}" _take_len)
        string(LENGTH "${_chunk}" _chunk_len)
        math(EXPR _combined_len "${_chunk_len} + ${_take_len}")
        if(_chunk_len GREATER 0 AND _combined_len GREATER 6000)
            string(APPEND _literal "\nR\"BAMBOO_WIN(${_chunk})BAMBOO_WIN\"")
            set(_chunk "")
        endif()
        string(APPEND _chunk "${_take}")
        math(EXPR _pos "${_pos} + ${_advance}")
    endwhile()
    if(NOT _chunk STREQUAL "")
        string(APPEND _literal "\nR\"BAMBOO_WIN(${_chunk})BAMBOO_WIN\"")
    endif()
    if(_literal STREQUAL "")
        set(_literal "R\"BAMBOO_WIN()BAMBOO_WIN\"")
    endif()
    set(${out_var} "${_literal}" PARENT_SCOPE)
endfunction()
