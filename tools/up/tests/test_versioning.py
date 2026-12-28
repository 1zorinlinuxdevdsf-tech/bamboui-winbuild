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
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from up.errors import VersionError
from up.versioning import (bump, next_version, parse_version, tag_to_version,
                           version_sort_key, version_to_tag)


class VersioningTests(unittest.TestCase):
    def test_parse_and_str(self) -> None:
        self.assertEqual(str(parse_version("0.0.0")), "0.0.0")
        self.assertEqual(str(parse_version(" 10.0.0\n")), "10.0.0")
        self.assertEqual(parse_version("9.9.9"), parse_version("9.9.9"))

    def test_invalid_versions(self) -> None:
        for raw in ("", "1", "1.2", "1.2.3.4", "v0.0.1", "0.10.0", "0.0.10", "01.0.0", "-1.0.0", "1.2.x"):
            with self.subTest(raw=raw):
                with self.assertRaises(VersionError):
                    parse_version(raw)

    def test_odometer_rollovers(self) -> None:
        cases = {
            "0.0.0": "0.0.1",
            "0.0.8": "0.0.9",
            "0.0.9": "0.1.0",
            "0.1.0": "0.1.1",
            "0.9.9": "1.0.0",
            "1.0.0": "1.0.1",
            "9.9.9": "10.0.0",
            "10.0.0": "10.0.1",
            "10.9.9": "11.0.0",
            "99.9.9": "100.0.0",
        }
        for current, expected in cases.items():
            with self.subTest(current=current):
                self.assertEqual(next_version(current), expected)
                self.assertEqual(str(bump(current)), expected)

    def test_tags(self) -> None:
        self.assertEqual(version_to_tag("0.0.1"), "v0.0.1")
        self.assertEqual(version_to_tag("10.0.0", prefix="rel-"), "rel-10.0.0")
        self.assertEqual(tag_to_version("v0.0.1"), "0.0.1")
        self.assertEqual(tag_to_version("rel-10.0.0", prefix="rel-"), "10.0.0")
        with self.assertRaises(VersionError):
            tag_to_version("0.0.1")
        with self.assertRaises(VersionError):
            tag_to_version("x0.0.1")

    def test_sort_key_unbounded_major(self) -> None:
        versions = ["0.9.9", "10.0.0", "1.0.0", "0.0.1", "9.9.9"]
        self.assertEqual(sorted(versions, key=version_sort_key),
                         ["0.0.1", "0.9.9", "1.0.0", "9.9.9", "10.0.0"])
