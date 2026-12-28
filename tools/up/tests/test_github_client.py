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
"""Offline tests for GitHubClient docs-state logic (no network)."""

from __future__ import annotations

import base64
import sys
import unittest
from pathlib import Path
from urllib.parse import unquote

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from up.github import GitHubClient


class FakeContentsClient(GitHubClient):
    def __init__(self) -> None:
        super().__init__("fork-owner/fork-repo", token="test-token")
        self.files: dict[str, tuple[str, str]] = {}
        self.puts: list[dict] = []

    def request(self, method, path, body=None, allowed_statuses=(), parse_json=True, timeout=None):
        file_path = unquote(path.split("/contents/", 1)[1].split("?", 1)[0])
        if method == "GET":
            if file_path not in self.files:
                return None
            content, sha = self.files[file_path]
            return {"type": "file", "content": base64.b64encode(content.encode()).decode(), "sha": sha}
        if method == "PUT":
            assert body is not None
            assert body.get("branch") == "main"
            content = base64.b64decode(body["content"]).decode()
            sha = f"sha{len(self.puts) + 1}"
            self.files[file_path] = (content, sha)
            self.puts.append(body)
            return {"commit": {"sha": f"commit{len(self.puts)}", "html_url": "https://example.test/commit"}}
        raise AssertionError(f"unexpected request {method} {path}")


class GitHubDocsStateTests(unittest.TestCase):
    def test_missing_state_fails_closed(self) -> None:
        client = FakeContentsClient()
        state = client.read_state("main", "docs-sync.state")
        self.assertFalse(state.enabled)
        self.assertIn("missing", state.reason)

    def test_enable_disable_idempotent_and_verified(self) -> None:
        client = FakeContentsClient()
        result = client.write_state("main", "docs-sync.state", True, "release v0.0.1")
        self.assertTrue(result.changed)
        self.assertTrue(result.state.enabled)
        self.assertEqual(result.commit_sha, "commit1")
        self.assertEqual(len(client.puts), 1)
        self.assertEqual(client.puts[0]["message"], "chore(docs): enable automatic docs sync")
        self.assertTrue(client.read_state("main", "docs-sync.state").enabled)

        again = client.write_state("main", "docs-sync.state", True, "again")
        self.assertFalse(again.changed)
        self.assertEqual(len(client.puts), 1)

        disabled = client.write_state("main", "docs-sync.state", False, "release finished")
        self.assertTrue(disabled.changed)
        self.assertFalse(disabled.state.enabled)
        self.assertEqual(len(client.puts), 2)
        self.assertEqual(client.puts[1]["message"], "chore(docs): disable automatic docs sync")
        self.assertFalse(client.read_state("main", "docs-sync.state").enabled)

        again_disabled = client.write_state("main", "docs-sync.state", False, "again")
        self.assertFalse(again_disabled.changed)
        self.assertEqual(len(client.puts), 2)

    def test_malformed_state_fails_closed_but_can_be_repaired(self) -> None:
        client = FakeContentsClient()
        client.files["docs-sync.state"] = ("{broken", "badsha")
        state = client.read_state("main", "docs-sync.state")
        self.assertFalse(state.enabled)
        self.assertIn("malformed", state.reason)
        repaired = client.write_state("main", "docs-sync.state", True, "repair")
        self.assertTrue(repaired.changed)
        self.assertEqual(client.puts[0].get("sha"), "badsha")
        self.assertTrue(client.read_state("main", "docs-sync.state").enabled)


if __name__ == "__main__":
    unittest.main()
