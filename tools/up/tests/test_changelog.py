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

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[2]
REPO_ROOT = TOOLS_DIR.parent
sys.path.insert(0, str(TOOLS_DIR))

from up.changelog import (MARKER, parse_changelog_file, parse_changelog_text,
                          release_body, release_title, scaffold_changelog,
                          validate_changelog_dir)
from up.errors import ChangelogError

VALID = """# 0.0.1 — First release

## Summary of changes
- Added the release pipeline.

## Bugs fixed / PRs accepted
- Fixed one bug.

<!-- extended -->
## Extended version

### Tooling
- Detailed note.
- Another note.

### CI
- Runs on Linux and Windows.
"""


class ChangelogTests(unittest.TestCase):
    def test_valid_parse_and_extract(self) -> None:
        parsed = parse_changelog_text(VALID, expected_version="0.0.1")
        self.assertEqual(parsed.version, "0.0.1")
        self.assertEqual(parsed.title, "First release")
        self.assertEqual(parsed.heading, "# 0.0.1 — First release")
        self.assertIn("Added the release pipeline", parsed.short_body)
        self.assertNotIn("Extended version", parsed.short_body)
        self.assertNotIn(MARKER, parsed.short_body)
        self.assertIn("## Extended version", parsed.full_web)
        self.assertIn("### Tooling", parsed.full_web)
        self.assertNotIn(MARKER, parsed.full_web)
        body = release_body(parsed, "https://example.test/docs/changelog-{version}")
        self.assertIn("Added the release pipeline", body)
        self.assertNotIn("Extended version", body)
        self.assertNotIn("Detailed note", body)
        self.assertTrue(body.rstrip().endswith("[Read the extended changelog](https://example.test/docs/changelog-0.0.1)"))
        self.assertEqual(release_title(parsed, "{tag} — {title}", "v0.0.1"), "v0.0.1 — First release")

    def test_frontmatter_rejected(self) -> None:
        text = "---\ntitle: x\n---\n" + VALID
        with self.assertRaises(ChangelogError) as ctx:
            parse_changelog_text(text, expected_version="0.0.1")
        self.assertIn("frontmatter", str(ctx.exception))

    def test_missing_marker_rejected(self) -> None:
        with self.assertRaises(ChangelogError) as ctx:
            parse_changelog_text(VALID.replace(MARKER, ""), expected_version="0.0.1")
        self.assertIn("missing", str(ctx.exception))

    def test_wrong_version_rejected(self) -> None:
        with self.assertRaises(ChangelogError) as ctx:
            parse_changelog_text(VALID, expected_version="0.0.2")
        self.assertIn("does not match", str(ctx.exception))

    def test_bad_heading_rejected(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("0.0.1 — First release", "0.0.1 - First release"))
        with self.assertRaises(ChangelogError):
            parse_changelog_text("---\n" + VALID)

    def test_missing_sections_rejected(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("## Summary of changes\n- Added the release pipeline.\n\n", ""))
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("## Bugs fixed / PRs accepted\n- Fixed one bug.\n\n", ""))

    def test_short_section_requires_bullets(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("- Added the release pipeline.", "No bullets here."))

    def test_extended_requires_heading_and_areas(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("## Extended version\n", ""))
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.split("<!-- extended -->")[0] + "<!-- extended -->\n## Extended version\n")
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("- Detailed note.\n- Another note.\n", ""))

    def test_extended_heading_before_marker_rejected(self) -> None:
        text = VALID.replace("## Extended version\n", "")
        text = text.replace("## Summary of changes", "## Extended version\n\n## Summary of changes")
        with self.assertRaises(ChangelogError):
            parse_changelog_text(text)

    def test_extra_short_heading_rejected(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("## Bugs fixed / PRs accepted", "## Notes"))

    def test_duplicate_marker_rejected(self) -> None:
        with self.assertRaises(ChangelogError):
            parse_changelog_text(VALID.replace("### CI", f"{MARKER}\n\n### CI"))

    def test_scaffold_is_valid(self) -> None:
        text = scaffold_changelog("0.0.2", "Second release")
        parsed = parse_changelog_text(text, expected_version="0.0.2")
        self.assertEqual(parsed.title, "Second release")
        self.assertIn(MARKER, text)
        self.assertIn("SPDX-License-Identifier: Apache-2.0", text)
        # License comment lives in the extended part, absent from the release body.
        body = release_body(parsed, "https://example.test/x-{version}")
        self.assertNotIn("SPDX", body)

    def test_file_validation_and_directory(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            (directory / "README.md").write_text("not a changelog", encoding="utf-8")
            good = directory / "changelog-0.0.1.md"
            good.write_text(VALID, encoding="utf-8")
            parsed = validate_changelog_dir(directory)
            self.assertEqual([c.version for c in parsed], ["0.0.1"])
            # filename/content mismatch
            bad = directory / "changelog-0.0.2.md"
            bad.write_text(VALID, encoding="utf-8")
            with self.assertRaises(ChangelogError):
                validate_changelog_dir(directory)
            bad.unlink()
            bad.write_text(VALID.replace("# 0.0.1 —", "# 0.0.2 —"), encoding="utf-8")
            parsed = validate_changelog_dir(directory)
            self.assertEqual([c.version for c in parsed], ["0.0.2", "0.0.1"])
            with self.assertRaises(ChangelogError):
                parse_changelog_file(directory / "missing.md", expected_version="0.0.1")

    def test_standalone_cli_extract(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / ".up.json").write_text(json.dumps({
                "version_file": "VERSION",
                "version_files": [],
                "tag_prefix": "v",
                "default_branch": "main",
                "release_workflow": "release.yml",
                "release_title_template": "{tag} — {title}",
                "changelog_dir": "docs/changelog",
                "changelog_url": "https://example.test/docs/changelog-{version}",
                "github": {"repository": "auto"},
                "docs": {"state_file": "docs-sync.state"},
            }), encoding="utf-8")
            (root / "VERSION").write_text("0.0.1\n", encoding="utf-8")
            (root / "docs" / "changelog").mkdir(parents=True)
            (root / "docs" / "changelog" / "changelog-0.0.1.md").write_text(VALID, encoding="utf-8")
            script = TOOLS_DIR / "up" / "changelog.py"
            proc = subprocess.run(
                [sys.executable, str(script), "--root", str(root), "extract",
                 "--version", "0.0.1", "--format", "release"],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertIn("Read the extended changelog", proc.stdout)
            self.assertNotIn("## Extended version", proc.stdout)
            proc_json = subprocess.run(
                [sys.executable, str(script), "--root", str(root), "extract",
                 "--version", "0.0.1", "--format", "json"],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            self.assertEqual(proc_json.returncode, 0, proc_json.stderr)
            data = json.loads(proc_json.stdout)
            self.assertEqual(data["version"], "0.0.1")
            self.assertIn("### Tooling", data["full_web"])
