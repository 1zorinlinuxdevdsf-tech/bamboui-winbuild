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

# Builds the ported example (1.html + 1.css -> 1.cpp) against the BamboUI
# library already in build/, and optionally opens the window.
#
#   port/examples/run-1.sh          # port + compile + link
#   port/examples/run-1.sh --run    # port + compile + link + open the window
#
# Nothing in the core is touched: the linker just points at
# build/libbamboo.so.

set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
repo="$(cd "$root/.." && pwd)"

if [[ ! -x "$root/build/bui" ]]; then
    cmake -S "$root" -B "$root/build" >/dev/null
    cmake --build "$root/build" -j >/dev/null
fi

# Port web -> native. Relative paths keep the generated header stable.
(cd "$root" && build/bui --port --web --to --native examples/1.html \
    -o examples/1.cpp >/dev/null)

mkdir -p "$root/build"
g++ -std=c++20 -O2 \
    -I"$repo/include" -I"$repo/build/generated" \
    "$here/1_app.cpp" "$here/1.cpp" \
    -o "$root/build/1_demo" \
    -L"$repo/build" \
    -Wl,-rpath,"$repo/build:$repo/third_party/glfw/lib" \
    -lbamboo \
    "$repo/third_party/dawn/lib64/libwebgpu_dawn.a" \
    "$repo/third_party/glfw/lib/libglfw.so.3.4" \
    -lrt -ldl -lpthread

echo "built: $root/build/1_demo"

if [[ "${1:-}" == "--run" ]]; then
    exec "$root/build/1_demo"
fi
