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

# Downloads every remote asset a saved page references into one folder, so
# `bui --assets <folder>` can map them by file name.
#
#   port/scripts/fetch-assets.sh page.html assets/ [extra.css ...]
#
# Reads <img src>, srcset, data-src, poster, inline style url(...) and every
# url(...) in the given stylesheets. Relative/rooted URLs resolve against
# $ASSET_BASE (default https://wise.com), which is where the page was saved
# from. The porter itself never touches the network: it only rewrites a remote
# URL to a local file when one with the same name already exists.
set -euo pipefail

page="${1:?usage: fetch-assets.sh <page.html> <assets-dir> [css ...]}"
dir="${2:?usage: fetch-assets.sh <page.html> <assets-dir> [css ...]}"
shift 2 || true
mkdir -p "$dir"

ASSET_BASE="${ASSET_BASE:-https://wise.com}" python3 - "$page" "$dir" "$@" <<'PY'
import os, re, subprocess, sys, urllib.parse
from pathlib import Path

page, out_dir = sys.argv[1], Path(sys.argv[2])
css_files = sys.argv[3:]
base = os.environ.get("ASSET_BASE", "https://wise.com").rstrip("/")
exts = (".png", ".jpg", ".jpeg", ".gif", ".webp", ".svg", ".ico", ".avif",
        ".woff", ".woff2", ".ttf", ".otf")

def norm(url):
    url = url.strip().strip("'\"")
    if not url or url.startswith("data:") or url.startswith("#"):
        return None
    if url.startswith("//"):
        url = "https:" + url
    elif url.startswith("/"):
        url = base + url
    elif not re.match(r"https?://", url):
        return None
    clean = url.split("#")[0]
    path = urllib.parse.urlparse(clean).path.lower()
    if not path.endswith(exts):
        return None
    return clean

def add(found, text):
    if not text:
        return
    for m in re.finditer(r"https?://[^\s\"'<>()]+|//[^\s\"'<>()]+|/[^\s\"'<>()]*", text):
        url = norm(m.group(0))
        if url:
            found.add(url)
    for m in re.finditer(r"url\(([^)]+)\)", text, re.I):
        url = norm(m.group(1))
        if url:
            found.add(url)

found = set()
html = Path(page).read_text(errors="replace")
# srcset: "url 1x, url 2x" — every candidate is useful at some density.
for attr in ("src", "data-src", "data-srcset", "srcset"):
    for m in re.finditer(attr + r"\s*=\s*([\"'])(.*?)\1", html, re.I | re.S):
        value = m.group(2)
        if attr == "srcset":
            for part in value.split(","):
                add(found, part.strip().split(" ")[0])
        else:
            add(found, value)
for m in re.finditer(r"style\s*=\s*([\"'])(.*?)\1", html, re.I | re.S):
    add(found, m.group(2))
for css in css_files:
    try:
        add(found, Path(css).read_text(errors="replace"))
    except OSError:
        pass

ok = fail = 0
for url in sorted(found):
    name = os.path.basename(urllib.parse.urlparse(url).path)
    if not name:
        continue
    dest = out_dir / name
    if dest.exists() and dest.stat().st_size > 0:
        continue
    result = subprocess.run(
        ["curl", "-fsSL", "--max-time", "30",
         "-A", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/124 Safari/537.36",
         "-e", "https://wise.com/", url, "-o", str(dest)],
        capture_output=True)
    if result.returncode == 0 and dest.exists() and dest.stat().st_size > 0:
        ok += 1
        print("ok  ", name)
    else:
        fail += 1
        print("fail", url, file=sys.stderr)
print(f"assets: {ok} downloaded, {fail} failed, {len(found)} referenced")
PY
