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

# Opens the same UI twice: 1.html in the browser and its port in a native
# BamboUI window, so they can be compared side by side.
#
#   port/examples/compare.sh
#
# The page is served over HTTP because sandboxed browsers (flatpak) refuse to
# load a sibling stylesheet over file://. The server dies when the window closes.

set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"

"$here/run-1.sh"

port="$(python3 -c 'import socket
s = socket.socket()
s.bind(("127.0.0.1", 0))
print(s.getsockname()[1])
s.close()')"

python3 -m http.server "$port" --bind 127.0.0.1 --directory "$here" \
    >/tmp/bui-compare-http.log 2>&1 &
server=$!
trap 'kill "$server" 2>/dev/null || true' EXIT

sleep 1
xdg-open "http://127.0.0.1:$port/1.html" >/dev/null 2>&1 &

echo "browser: http://127.0.0.1:$port/1.html"
echo "native : $root/build/1_demo"
echo "close the native window to stop the server"

# Run in the foreground: when the window closes, the trap stops the server.
"$root/build/1_demo"
