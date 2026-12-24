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

# Cross-compile BamboUI for Windows (x86_64, MSVC ABI) from a Linux host.
#
#   cmake -S . -B build-win-msvc \
#       -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/windows-msvc.cmake \
#       -DBAMBOO_DAWN_ROOT=$PWD/third_party/dawn-win -DXWIN_ROOT=/path/to/xwin-splat
#
# Clang in MSVC mode is the correct pairing for the MSVC-built Dawn
# static library (matching mangling + SEH), and the resulting DLL is
# consumable by regular MSVC-built apps, unlike a MinGW build.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" CACHE STRING "Runtime library" FORCE)
# Host compiler implicit dirs (/usr/include etc.) must not leak into the
# cross build: some projects re-export them as -I flags.
set(CMAKE_C_IMPLICIT_INCLUDE_DIRECTORIES "")
set(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES "")
# Host headers must never leak into the cross build (find_path in deps
# like FreeType would otherwise add /usr/include to compile lines).
set(CMAKE_IGNORE_PATH "/usr/include;/usr/local/include;/usr/include/x86_64-linux-gnu")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

if(NOT CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER clang)
endif()
if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER clang++)
endif()
set(CMAKE_C_COMPILER_TARGET x86_64-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-windows-msvc)
set(CMAKE_LINKER_TYPE LLD_LINK)

set(XWIN_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.win-deps/xwin-sdk" CACHE PATH "xwin splat root (CRT + Windows SDK)")
file(GLOB _sdk_versions LIST_DIRECTORIES true "${XWIN_ROOT}/sdk/lib/*")
set(_sdkver "")
foreach(_d IN LISTS _sdk_versions)
    if(IS_DIRECTORY "${_d}")
        get_filename_component(_sdkver "${_d}" NAME)
    endif()
endforeach()

# Headers come from a case-insensitive symlink mirror of the splat: SDK
# headers use canonical case (Windows.h) while sources include lowercase
# (windows.h), which only works on case-insensitive filesystems.
set(_xwin_ci "${XWIN_ROOT}-ci")
set(_xwin_includes
    "${_xwin_ci}/crt/include"
    "${_xwin_ci}/sdk/include/ucrt"
    "${_xwin_ci}/sdk/include/shared"
    "${_xwin_ci}/sdk/include/um"
    "${_xwin_ci}/sdk/include/winrt"
    "${_xwin_ci}/sdk/include/cppwinrt")
set(_xwin_libs
    "${XWIN_ROOT}/crt/lib/x86_64"
    "${XWIN_ROOT}/sdk/lib/ucrt/x86_64"
    "${XWIN_ROOT}/sdk/lib/um/x86_64")

set(_imsvc_flags "")
foreach(_inc IN LISTS _xwin_includes)
    string(APPEND _imsvc_flags " -isystem ${_inc}")
endforeach()
set(CMAKE_C_FLAGS_INIT "${_imsvc_flags} -nostdinc -DNOMINMAX -DWIN32_LEAN_AND_MEAN")
set(CMAKE_CXX_FLAGS_INIT "${_imsvc_flags} -nostdinc -nostdinc++ -DNOMINMAX -DWIN32_LEAN_AND_MEAN")
set(CMAKE_RC_FLAGS_INIT "${_imsvc_flags}")
if(NOT CMAKE_ASM_COMPILER)
    set(CMAKE_ASM_COMPILER clang)
endif()
set(CMAKE_ASM_FLAGS_INIT "--target=x86_64-windows-msvc")

set(_libpath_flags "")
foreach(_lib IN LISTS _xwin_libs)
    string(APPEND _libpath_flags " -L${_lib}")
endforeach()
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld -Wl,/force:multiple -fno-profile-instr-generate -fno-profile-instr-use${_libpath_flags}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld -Wl,/force:multiple -fno-profile-instr-generate -fno-profile-instr-use${_libpath_flags}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld${_libpath_flags}")
