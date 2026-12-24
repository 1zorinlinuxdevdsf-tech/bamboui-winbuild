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

# Golden + compile checks for the porter.
#
#   port/tests/run.sh
#
# The golden diff protects the generated code shape; the syntax check proves
# the emitted C++ compiles against the real BamboUI headers without building
# the renderer.

set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
repo="$(cd "$root/.." && pwd)"
bui="$root/build/bui"

if [[ ! -x "$bui" ]]; then
    cmake -S "$root" -B "$root/build" >/dev/null
    cmake --build "$root/build" -j >/dev/null
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# Relative paths keep the generated header stable across machines.
cd "$root"

"$bui" --port --web --to --native "examples/button/index.html" \
    -o "$work/button.cpp" >/dev/null
diff -u "$here/golden/button.cpp" "$work/button.cpp"
echo "golden   button"

g++ -std=c++20 -fsyntax-only -I"$repo/include" -I"$repo/build/generated" "$work/button.cpp"
echo "compile  button (elements)"

"$bui" --port --web --to --native "examples/button/index.html" \
    -o "$work/button_components.cpp" --components >/dev/null
g++ -std=c++20 -fsyntax-only -I"$repo/include" -I"$repo/build/generated" \
    "$work/button_components.cpp"
echo "compile  button (components)"

# Example 1: the stylesheet comes from the <link>, resolved next to the page.
"$bui" --port --web --to --native "examples/1.html" -o "$work/1.cpp" >/dev/null
diff -u "$root/examples/1.cpp" "$work/1.cpp"
echo "golden   example 1"

g++ -std=c++20 -fsyntax-only -I"$repo/include" -I"$repo/build/generated" "$work/1.cpp"
echo "compile  example 1"

# The registry v2 features: :root, *, real combinators, :not(), :first-child,
# var(), calc(), named/numeric entities, @media screen vs print, and the HTML
# equivalence table (input type=submit -> button).
"$bui" --port --web --to --native "tests/cases/features.html" -o "$work/features.cpp" >/dev/null
diff -u "$here/golden/features.cpp" "$work/features.cpp"
echo "golden   features"

g++ -std=c++20 -fsyntax-only -I"$repo/include" -I"$repo/build/generated" "$work/features.cpp"
echo "compile  features"

# The full HTML5 example page: tables, forms, lists, inline markup, a linked
# stylesheet and dozens of elements. The widest net for emitter regressions.
"$bui" --port --web --to --native "examples/html5example/index.html" -o "$work/html5example.cpp" >/dev/null
diff -u "$here/golden/html5example.cpp" "$work/html5example.cpp"
echo "golden   html5example"

g++ -std=c++20 -fsyntax-only -I"$repo/include" -I"$repo/build/generated" "$work/html5example.cpp"
echo "compile  html5example"

echo "ok"
