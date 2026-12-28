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
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from up.config import load_config
from up.errors import ConfigError


def base_config() -> dict:
    return {
        "version_file": "VERSION",
        "version_files": [{"path": "CMakeLists.txt", "pattern": "project(X VERSION {version})"}],
        "tag_prefix": "v",
        "default_branch": "auto",
        "release_workflow": "release.yml",
        "release_title_template": "{tag} — {title}",
        "changelog_dir": "docs/changelog",
        "changelog_url": "https://example.test/docs/changelog-{version}",
        "github": {"repository": "auto"},
        "docs": {
            "workflow": "docs.yml",
            "state_file": "docs-sync.state",
            "pages_project": "site",
            "website_repository": "owner/site",
            "website_dir": "site",
            "build_command": "npm run build",
            "output_dir": "dist",
            "deploy_command": "npx wrangler pages deploy",
        },
    }


class ConfigTests(unittest.TestCase):
    def _write(self, directory: Path, data) -> None:
        (directory / ".up.json").write_text(
            data if isinstance(data, str) else json.dumps(data), encoding="utf-8"
        )

    def test_load_and_dotted_get(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self._write(root, base_config())
            cfg = load_config(root)
            self.assertEqual(cfg.get("version_file"), "VERSION")
            self.assertEqual(cfg.get("docs.pages_project"), "site")
            self.assertEqual(cfg.require("docs.website_repository"), "owner/site")
            self.assertEqual(cfg.get("missing.key", "fallback"), "fallback")
            self.assertEqual(cfg.changelog_path_for("0.0.1"), (root / "docs/changelog/changelog-0.0.1.md").resolve())
            self.assertEqual(cfg.fmt_changelog_url("0.0.1"), "https://example.test/docs/changelog-0.0.1")
            self.assertEqual(cfg.fmt_release_title("v0.0.1", "0.0.1", "Title"), "v0.0.1 — Title")

    def test_fork_override_and_defaults(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            data = base_config()
            data["changelog_url"] = "https://fork.example/changelog/{version}"
            data["docs"] = {"pages_project": "fork-site"}
            self._write(root, data)
            cfg = load_config(root)
            self.assertEqual(cfg.get("docs.pages_project"), "fork-site")
            # Defaults still fill unspecified nested docs keys.
            self.assertEqual(cfg.get("docs.workflow"), "docs.yml")
            self.assertEqual(cfg.get("docs.state_file"), "docs-sync.state")
            self.assertEqual(cfg.fmt_changelog_url("0.1.0"), "https://fork.example/changelog/0.1.0")

    def test_missing_config(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ConfigError):
                load_config(tmp)

    def test_invalid_json(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self._write(root, "{not json")
            with self.assertRaises(ConfigError):
                load_config(root)

    def test_invalid_fields(self) -> None:
        for mutate in (
            lambda d: d.update({"changelog_url": "https://example.test/no-placeholder"}),
            lambda d: d.update({"version_files": [{"path": "x", "pattern": "no placeholder"}]}),
            lambda d: d.update({"tag_prefix": ""}),
            lambda d: d.update({"docs": "not-an-object"}),
        ):
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                data = base_config()
                mutate(data)
                self._write(root, data)
                with self.assertRaises(ConfigError):
                    load_config(root)
