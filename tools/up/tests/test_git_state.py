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

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from up.errors import StateError
from up.git import (detect_repository, normalize_repository,
                    parse_remote_repository, resolve_default_branch)
from up.state import (format_state, make_state, missing_state,
                      parse_state_text, read_state_file, state_gate)


class RemoteParsingTests(unittest.TestCase):
    def test_parse_remote_repository(self) -> None:
        cases = {
            "https://github.com/owner/repo.git": "owner/repo",
            "https://github.com/owner/repo": "owner/repo",
            "https://token@github.com/owner/repo.git": "owner/repo",
            "git@github.com:owner/repo.git": "owner/repo",
            "ssh://git@github.com/owner/repo.git": "owner/repo",
            "ssh://git@github.com:22/owner/repo": "owner/repo",
            "git+ssh://git@github.com/owner/repo.git": "owner/repo",
        }
        for url, expected in cases.items():
            with self.subTest(url=url):
                self.assertEqual(parse_remote_repository(url), expected)
        for bad in (None, "", "not-a-remote", "/local/path/repo", "https://github.com/onlyone"):
            with self.subTest(bad=bad):
                self.assertIsNone(parse_remote_repository(bad))

    def test_normalize_repository(self) -> None:
        self.assertEqual(normalize_repository("Owner/Repo.git"), "Owner/Repo")
        self.assertIsNone(normalize_repository("bad repo/name"))


class RepoDetectionTests(unittest.TestCase):
    def _repo(self, tmp: Path, remote: str | None = "https://github.com/fork-owner/fork-repo.git") -> None:
        subprocess.run(["git", "init", "-q", "-b", "main"], cwd=tmp, check=True)
        if remote:
            subprocess.run(["git", "remote", "add", "origin", remote], cwd=tmp, check=True)

    def test_fork_detection_from_remote(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self._repo(root)
            self.assertEqual(detect_repository(root, "auto", env={}), "fork-owner/fork-repo")

    def test_env_and_configured_override(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self._repo(root)
            self.assertEqual(
                detect_repository(root, "auto", env={"GITHUB_REPOSITORY": "env-owner/env-repo"}),
                "env-owner/env-repo",
            )
            self.assertEqual(
                detect_repository(root, "configured/repo", env={"GITHUB_REPOSITORY": "env-owner/env-repo"}),
                "configured/repo",
            )

    def test_default_branch_explicit_and_local_fallback(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self._repo(root)
            self.assertEqual(resolve_default_branch(root, "trunk", allow_network=False), "trunk")
            self.assertEqual(resolve_default_branch(root, "auto", allow_network=False), "main")


class StateTests(unittest.TestCase):
    def test_parse_format_roundtrip(self) -> None:
        state = make_state(True, "release v0.0.1", updated_at="2026-01-01T00:00:00Z")
        parsed = parse_state_text(format_state(state))
        self.assertEqual(parsed, state)
        self.assertTrue(parsed.enabled)

    def test_invalid_state(self) -> None:
        for text in ("not json", "[]", "{}", '{"enabled": "yes"}', '{"enabled": true, "reason": 1}'):
            with self.subTest(text=text):
                with self.assertRaises(StateError):
                    parse_state_text(text)

    def test_missing_and_malformed_fail_closed(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "docs-sync.state"
            self.assertFalse(read_state_file(path).enabled)
            self.assertEqual(read_state_file(path), missing_state())
            path.write_text("{broken", encoding="utf-8")
            with self.assertRaises(StateError):
                read_state_file(path, strict=True)
            gate = state_gate(path)
            self.assertFalse(gate.enabled)
            self.assertIn("fail-closed", gate.reason)
            path.write_text(json.dumps({"enabled": True, "reason": "ok"}), encoding="utf-8")
            self.assertTrue(state_gate(path).enabled)
