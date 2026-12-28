#!/usr/bin/env python3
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
"""Regenerate the markdown syntax data tables from Python's Unicode/HTML data.

Run from the repository root:
    python3 scripts/gen_markdown_data.py
"""

import html.entities
import json
import os
import pathlib
import unicodedata

HEADER = """// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0
//
// Generated data table from Python 3.12 unicodedata and html.entities.
// Do not edit by hand; regenerate with scripts/gen_markdown_data.py.

"""


def cstr(s: str) -> str:
    out = '"'
    for ch in s:
        cp = ord(ch)
        if ch == "\\":
            out += "\\\\"
        elif ch == '"':
            out += '\\"'
        elif ch == "\n":
            out += "\\n"
        elif ch == "\r":
            out += "\\r"
        elif ch == "\t":
            out += "\\t"
        elif cp < 0x20 or cp == 0x7F:
            out += "\\x%02x" % cp
        else:
            out += ch
    return out + '"'


def main() -> None:
    root = pathlib.Path(__file__).resolve().parent.parent
    out_dir = root / "components/markdown/syntax"
    out_dir.mkdir(parents=True, exist_ok=True)

    ents = {name[:-1]: value for name, value in html.entities.html5.items() if name.endswith(";")}
    with (out_dir / "entities_data.inc").open("w", encoding="utf-8") as f:
        f.write(HEADER)
        f.write("// HTML5 named character references (name without & and ; -> UTF-8).\n")
        f.write("struct EntityEntry { const char* name; const char* value; };\n")
        f.write("inline constexpr EntityEntry kHtml5Entities[] = {\n")
        for name, value in sorted(ents.items()):
            f.write("    {%s, %s},\n" % (cstr(name), cstr(value)))
        f.write("};\n")
        f.write("inline constexpr size_t kHtml5EntityCount = sizeof(kHtml5Entities) / sizeof(kHtml5Entities[0]);\n")

    low, fold = [], []
    for cp in range(0x80, 0x110000):
        if 0xD800 <= cp <= 0xDFFF:
            continue
        ch = chr(cp)
        if ch.lower() != ch:
            low.append((cp, ch.lower()))
        if ch.casefold() != ch:
            fold.append((cp, ch.casefold()))
    with (out_dir / "unicode_data.inc").open("w", encoding="utf-8") as f:
        f.write(HEADER)
        f.write("struct CaseEntry { uint32_t cp; const char* out; };\n")
        f.write("inline constexpr CaseEntry kUnicodeLower[] = {\n")
        for cp, value in low:
            f.write("    {0x%X, %s},\n" % (cp, cstr(value)))
        f.write("};\n")
        f.write("inline constexpr size_t kUnicodeLowerCount = sizeof(kUnicodeLower) / sizeof(kUnicodeLower[0]);\n")
        f.write("inline constexpr CaseEntry kUnicodeCaseFold[] = {\n")
        for cp, value in fold:
            f.write("    {0x%X, %s},\n" % (cp, cstr(value)))
        f.write("};\n")
        f.write("inline constexpr size_t kUnicodeCaseFoldCount = sizeof(kUnicodeCaseFold) / sizeof(kUnicodeCaseFold[0]);\n")

    ranges = []
    start = prev = None
    for cp in range(0x110000):
        cat = "Cs" if 0xD800 <= cp <= 0xDFFF else unicodedata.category(chr(cp))
        word = cat[0] in "LNM" or cat == "Pc"
        if word:
            if start is None:
                start = prev = cp
            elif cp == prev + 1:
                prev = cp
            else:
                ranges.append((start, prev))
                start = prev = cp
        elif start is not None:
            ranges.append((start, prev))
            start = prev = None
    if start is not None:
        ranges.append((start, prev))
    with (out_dir / "unicode_word_data.inc").open("w", encoding="utf-8") as f:
        f.write(HEADER)
        f.write("struct CodepointRange { uint32_t begin; uint32_t end; };\n")
        f.write("inline constexpr CodepointRange kUnicodeWordRanges[] = {\n")
        for a, b in ranges:
            f.write("    {0x%X, 0x%X},\n" % (a, b))
        f.write("};\n")
        f.write("inline constexpr size_t kUnicodeWordRangeCount = sizeof(kUnicodeWordRanges) / sizeof(kUnicodeWordRanges[0]);\n")


if __name__ == "__main__":
    main()
