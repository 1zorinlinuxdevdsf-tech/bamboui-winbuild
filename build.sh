#!/usr/bin/env bash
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

# BamboUI build driver.
#
#   ./build.sh --linux            native libbamboo.so (default)
#   ./build.sh --windows          cross-compiled bamboo.dll (MSVC)
#   ./build.sh --both             both platforms
#   ./build.sh --test             also build and run tests
#   ./build.sh --clean            remove the platform build directory first
#   ./build.sh --jobs N
#
# The Windows path is the Linux-host MSVC cross build described in
# docs/en/getting-started/install.md (clang in MSVC mode + xwin SDK + Dawn for
# Windows). It needs the .win-deps and third_party/dawn-win directories.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

BUILD_LINUX=0
BUILD_WIN=0
RUN_TESTS=0
CLEAN=0
JOBS="$(nproc 2>/dev/null || echo 4)"

usage() {
    cat <<'TXT'
BamboUI build driver.

  ./build.sh --linux            native libbamboo.so (default)
  ./build.sh --windows          cross-compiled bamboo.dll (MSVC)
  ./build.sh --both             both platforms
  ./build.sh --test             also build and run tests
  ./build.sh --clean            remove the platform build directory first
  ./build.sh --jobs N           parallel compile jobs

Windows needs .win-deps and third_party/dawn-win (see
 docs/en/getting-started/install.md).
TXT
}

while (($#)); do
    case "$1" in
        --linux) BUILD_LINUX=1 ;;
        --windows|--win) BUILD_WIN=1 ;;
        --both|--all) BUILD_LINUX=1; BUILD_WIN=1 ;;
        --test|--tests) RUN_TESTS=1 ;;
        --clean) CLEAN=1 ;;
        --jobs|-j)
            shift
            [[ $# -gt 0 ]] || { echo "--jobs needs a number" >&2; exit 2; }
            JOBS="$1"
            ;;
        --help|-h) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if ((BUILD_LINUX == 0 && BUILD_WIN == 0)); then
    BUILD_LINUX=1
fi

build_linux() {
    local dir="$ROOT/build"
    if ((CLEAN)); then rm -rf "$dir"; fi
    echo "== BamboUI / Linux ($dir)"
    cmake -S "$ROOT" -B "$dir" -DCMAKE_BUILD_TYPE=Release \
        ${BAMBOO_CMAKE_ARGS:+$BAMBOO_CMAKE_ARGS}
    local targets=(bamboo bamboo_treesitter)
    if ((RUN_TESTS)); then
        targets+=(bamboo_tests bamboo_code_editor_tests bamboo_terminal_tests)
    fi
    cmake --build "$dir" -j "$JOBS" --target "${targets[@]}"
    if ((RUN_TESTS)); then
        echo "== tests / Linux"
        "$dir/bamboo_tests"
        "$dir/bamboo_code_editor_tests"
        "$dir/bamboo_terminal_tests"
    fi
    echo "artifacts: $dir/libbamboo.so, $dir/libbamboo_treesitter.a"
}

build_windows() {
    local dir="$ROOT/build-win-msvc"
    local cl="$ROOT/.win-deps/toolchain/LLVM-23.1.7-Linux-X64/bin"
    if [[ ! -x "$cl/clang" || ! -x "$cl/clang++" ]]; then
        echo "Windows toolchain missing: $cl (see docs/en/getting-started/install.md)" >&2
        exit 1
    fi
    if [[ ! -d "$ROOT/third_party/dawn-win" ]]; then
        echo "Windows Dawn missing: third_party/dawn-win" >&2
        exit 1
    fi
    if ((CLEAN)); then rm -rf "$dir"; fi
    echo "== BamboUI / Windows ($dir)"
    export PATH="$cl:$PATH"
    export PKG_CONFIG_LIBDIR="$ROOT/.win-deps/deps-msvc/lib/pkgconfig:${HOME}/vcpkg/installed/x64-mingw-static/lib/pkgconfig"
    cmake -S "$ROOT" -B "$dir" \
        -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchains/windows-msvc.cmake" \
        -DCMAKE_C_COMPILER="$cl/clang" \
        -DCMAKE_CXX_COMPILER="$cl/clang++" \
        -DBAMBOO_DAWN_ROOT="$ROOT/third_party/dawn-win" \
        -DBAMBOO_DAWN_MODE=local \
        -DPKG_CONFIG_EXECUTABLE=/usr/bin/pkg-config \
        ${BAMBOO_CMAKE_ARGS:+$BAMBOO_CMAKE_ARGS}
    local targets=(bamboo bamboo_treesitter)
    if ((RUN_TESTS)); then targets+=(bamboo_tests); fi
    cmake --build "$dir" -j "$JOBS" --target "${targets[@]}"
    if ((RUN_TESTS)); then
        echo "== tests / Windows (Wine)"
        local prefix="${WINEPREFIX:-$HOME/.wine-bamboo}"
        mkdir -p "$prefix"
        WINEPREFIX="$prefix" WINEDEBUG="${WINEDEBUG:--all}" wine "$dir/bamboo_tests.exe"
    fi
    echo "artifacts: $dir/bamboo.dll, $dir/bamboo.lib, $dir/bamboo_treesitter.lib"
}

if ((BUILD_LINUX)); then build_linux; fi
if ((BUILD_WIN)); then build_windows; fi
