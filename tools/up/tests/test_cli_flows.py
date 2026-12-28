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
"""End-to-end CLI tests in temporary git repositories (no network)."""

from __future__ import annotations

import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[2]
CLI = TOOLS_DIR / "up" / "cli.py"
sys.path.insert(0, str(TOOLS_DIR))

from up.changelog import parse_changelog_file


def changelog_text(version: str, title: str = "Test release") -> str:
    return f"""# {version} — {title}

## Summary of changes
- Change for {version}.

## Bugs fixed / PRs accepted
- None.

<!-- extended -->
## Extended version

### Area
- Extended detail for {version}.
"""


def config_data(**overrides) -> dict:
    data = {
        "version_file": "VERSION",
        "version_files": [
            {"path": "CMakeLists.txt", "pattern": "project(BamboUI VERSION {version} LANGUAGES C CXX)"}
        ],
        "tag_prefix": "v",
        "default_branch": "main",
        "release_workflow": "release.yml",
        "release_title_template": "{tag} — {title}",
        "changelog_dir": "docs/changelog",
        "changelog_url": "https://example.test/docs/changelog-{version}",
        "github": {"repository": "auto"},
        "docs": {
            "workflow": "docs.yml",
            "state_file": "docs-sync.state",
            "pages_project": "test-site",
            "site_url": "https://example.test",
            "website_repository": "fork-owner/test-site",
            "website_dir": "site",
            "build_command": "npm run build",
            "output_dir": "dist",
            "deploy_command": "npx wrangler pages deploy",
        },
    }
    data.update(overrides)
    return data


class TempRepo:
    def __init__(self, version: str = "0.0.0", changelog_versions=("0.0.1",),
                 docs_enabled: bool = False) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.email", "test@example.test")
        self.git("config", "user.name", "Test User")
        self.git("remote", "add", "origin", "https://github.com/fork-owner/fork-repo.git")
        self.write(".up.json", json.dumps(config_data(), indent=2) + "\n")
        self.write("VERSION", version + "\n")
        self.write("CMakeLists.txt",
                   f"cmake_minimum_required(VERSION 3.22)\nproject(BamboUI VERSION {version} LANGUAGES C CXX)\n")
        self.write("docs-sync.state", json.dumps({
            "enabled": docs_enabled,
            "updated_at": "2026-01-01T00:00:00Z",
            "reason": "test fixture",
        }, indent=2) + "\n")
        for cv in changelog_versions:
            self.write(f"docs/changelog/changelog-{cv}.md", changelog_text(cv))
        self.commit_all("initial")

    @property
    def tmp(self) -> Path:
        return self.root

    def cleanup(self) -> None:
        self._tmp.cleanup()

    def write(self, relative: str, content: str) -> None:
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")

    def read(self, relative: str) -> str:
        return (self.root / relative).read_text(encoding="utf-8")

    def git(self, *args: str) -> subprocess.CompletedProcess[str]:
        env = os.environ.copy()
        env.pop("GITHUB_REPOSITORY", None)
        proc = subprocess.run(["git", *args], cwd=self.root, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        if args and args[0] in ("init", "config", "remote", "add", "commit", "tag"):
            if proc.returncode != 0:
                raise AssertionError(f"git {' '.join(args)} failed: {proc.stderr}")
        return proc

    def commit_all(self, message: str) -> None:
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)

    def cli(self, *args: str) -> subprocess.CompletedProcess[str]:
        env = os.environ.copy()
        for key in ("GITHUB_REPOSITORY", "GITHUB_TOKEN", "GH_TOKEN", "UP_GITHUB_TOKEN",
                    "DOCS_LOCAL_ROOT", "UP_ROOT"):
            env.pop(key, None)
        return subprocess.run(
            [sys.executable, str(CLI), "--root", str(self.root), *args],
            cwd=self.root,
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )


class CliFlowTests(unittest.TestCase):
    def setUp(self) -> None:
        self.repos: list[TempRepo] = []

    def tearDown(self) -> None:
        for repo in self.repos:
            repo.cleanup()

    def repo(self, **kwargs) -> TempRepo:
        repo = TempRepo(**kwargs)
        self.repos.append(repo)
        return repo

    def test_version_dry_run_and_release_no_push(self) -> None:
        repo = self.repo()
        head_before = repo.git("rev-parse", "HEAD").stdout.strip()

        dry = repo.cli("version", "--dry-run")
        self.assertEqual(dry.returncode, 0, dry.stdout + dry.stderr)
        self.assertIn("0.0.1", dry.stdout)
        self.assertIn("v0.0.1", dry.stdout)
        self.assertIn("valid", dry.stdout)
        self.assertEqual(repo.read("VERSION"), "0.0.0\n")
        self.assertEqual(repo.git("rev-parse", "HEAD").stdout.strip(), head_before)
        self.assertEqual(repo.git("tag", "--list").stdout.strip(), "")

        run = repo.cli("version", "--yes", "--no-push", "--no-watch")
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertEqual(repo.read("VERSION"), "0.0.1\n")
        self.assertIn("project(BamboUI VERSION 0.0.1 LANGUAGES C CXX)", repo.read("CMakeLists.txt"))
        self.assertEqual(repo.git("tag", "--list").stdout.splitlines(), ["v0.0.1"])
        self.assertEqual(repo.git("cat-file", "-t", "v0.0.1").stdout.strip(), "tag")
        self.assertEqual(repo.git("log", "-1", "--pretty=%s").stdout.strip(), "chore(release): v0.0.1")
        self.assertEqual(repo.git("status", "--porcelain").stdout.strip(), "")
        self.assertIn("docs/changelog/changelog-0.0.1.md", repo.git("ls-files").stdout)

        info = repo.cli("release", "info", "--tag", "v0.0.1", "--github-output")
        self.assertEqual(info.returncode, 0, info.stdout + info.stderr)
        self.assertIn("version=0.0.1", info.stdout)
        self.assertIn("tag=v0.0.1", info.stdout)
        self.assertIn("changelog_url=https://example.test/docs/changelog-0.0.1", info.stdout)
        bad_info = repo.cli("release", "info", "--tag", "v0.0.2")
        self.assertNotEqual(bad_info.returncode, 0)

    def test_version_requires_valid_changelog(self) -> None:
        missing = self.repo(changelog_versions=())
        dry = missing.cli("version", "--dry-run")
        self.assertNotEqual(dry.returncode, 0)
        self.assertIn("missing changelog", dry.stderr)
        self.assertEqual(missing.git("tag", "--list").stdout.strip(), "")

        malformed = self.repo(changelog_versions=())
        malformed.write("docs/changelog/changelog-0.0.1.md", "# 0.0.2 — Wrong version\n\n## Summary of changes\n- x\n")
        dry = malformed.cli("version", "--dry-run")
        self.assertNotEqual(dry.returncode, 0)
        self.assertIn("does not match", dry.stderr)

    def test_version_dirty_tree_guard(self) -> None:
        repo = self.repo()
        repo.write("unrelated.txt", "dirty\n")
        blocked = repo.cli("version", "--dry-run")
        self.assertNotEqual(blocked.returncode, 0)
        self.assertIn("dirty", blocked.stderr.lower())
        allowed = repo.cli("version", "--dry-run", "--allow-dirty")
        self.assertEqual(allowed.returncode, 0, allowed.stdout + allowed.stderr)
        self.assertIn("warning", allowed.stderr)
        self.assertEqual(repo.read("VERSION"), "0.0.0\n")

    def test_version_rollover_0_0_9_to_0_1_0(self) -> None:
        repo = self.repo(version="0.0.9", changelog_versions=("0.1.0",))
        run = repo.cli("version", "--yes", "--no-push", "--no-watch")
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertEqual(repo.read("VERSION"), "0.1.0\n")
        self.assertIn("VERSION 0.1.0", repo.read("CMakeLists.txt"))
        self.assertEqual(repo.git("tag", "--list").stdout.strip(), "v0.1.0")

    def test_changelog_scaffold_and_validate(self) -> None:
        repo = self.repo(changelog_versions=())
        scaffold = repo.cli("changelog", "--title", "Scaffolded release")
        self.assertEqual(scaffold.returncode, 0, scaffold.stdout + scaffold.stderr)
        path = repo.root / "docs/changelog/changelog-0.0.1.md"
        self.assertTrue(path.is_file())
        parsed = parse_changelog_file(path, expected_version="0.0.1")
        self.assertEqual(parsed.title, "Scaffolded release")
        validate = repo.cli("changelog", "validate", "--all")
        self.assertEqual(validate.returncode, 0, validate.stdout + validate.stderr)
        refused = repo.cli("changelog", "--title", "Again")
        self.assertNotEqual(refused.returncode, 0)
        forced = repo.cli("changelog", "--title", "Again", "--force")
        self.assertEqual(forced.returncode, 0, forced.stdout + forced.stderr)
        extract = repo.cli("changelog", "extract", "--version", "0.0.1", "--format", "release")
        self.assertEqual(extract.returncode, 0, extract.stdout + extract.stderr)
        self.assertIn("Read the extended changelog", extract.stdout)
        self.assertNotIn("## Extended version", extract.stdout)
        web = repo.cli("changelog", "extract", "--version", "0.0.1", "--format", "web")
        self.assertEqual(web.returncode, 0, web.stdout + web.stderr)
        self.assertIn("## Extended version", web.stdout)
        self.assertNotIn("<!-- extended -->", web.stdout)

    def test_version_commits_untracked_changelog(self) -> None:
        repo = self.repo(changelog_versions=())
        scaffold = repo.cli("changelog", "--title", "Fresh release")
        self.assertEqual(scaffold.returncode, 0, scaffold.stdout + scaffold.stderr)
        # The new changelog is untracked; up version must allow it and commit it.
        run = repo.cli("version", "--yes", "--no-push", "--no-watch")
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        names = repo.git("show", "--name-only", "--pretty=", "HEAD").stdout.splitlines()
        self.assertIn("docs/changelog/changelog-0.0.1.md", names)
        self.assertIn("VERSION", names)
        self.assertIn("CMakeLists.txt", names)

    def test_status_doctor_and_docs_offline(self) -> None:
        repo = self.repo()
        status = repo.cli("status", "--offline", "--json")
        self.assertEqual(status.returncode, 0, status.stdout + status.stderr)
        data = json.loads(status.stdout)
        self.assertEqual(data["version"], "0.0.0")
        self.assertEqual(data["next_version"], "0.0.1")
        self.assertEqual(data["repository"], "fork-owner/fork-repo")
        self.assertEqual(data["default_branch"], "main")
        self.assertFalse(data["docs_sync"]["local"]["enabled"])
        self.assertTrue(data["next_changelog"]["valid"])

        doctor = repo.cli("doctor", "--offline")
        self.assertEqual(doctor.returncode, 0, doctor.stdout + doctor.stderr)
        self.assertIn("0 failure(s)", doctor.stdout)

        docs_status = repo.cli("docs", "status", "--offline", "--json")
        self.assertEqual(docs_status.returncode, 0, docs_status.stdout + docs_status.stderr)
        docs_data = json.loads(docs_status.stdout)
        self.assertFalse(docs_data["local"]["enabled"])

        gate = repo.cli("docs", "state", "--offline", "--github-output")
        self.assertEqual(gate.returncode, 0, gate.stdout + gate.stderr)
        self.assertIn("enabled=false", gate.stdout)

        enable_dry = repo.cli("docs", "enable", "--dry-run", "--reason", "test")
        self.assertEqual(enable_dry.returncode, 0, enable_dry.stdout + enable_dry.stderr)
        self.assertIn("false -> true", enable_dry.stdout)
        self.assertIn("fork-owner/fork-repo", enable_dry.stdout)
        self.assertIn("docs-sync.state", enable_dry.stdout)

        deploy_dry = repo.cli("docs", "deploy", "--workflow", "--dry-run")
        self.assertEqual(deploy_dry.returncode, 0, deploy_dry.stdout + deploy_dry.stderr)
        self.assertIn("workflow dispatch", deploy_dry.stdout)

        release_deploy_dry = repo.cli("deploy", "--dry-run")
        self.assertEqual(release_deploy_dry.returncode, 0, release_deploy_dry.stdout + release_deploy_dry.stderr)
        self.assertIn("v0.0.0", release_deploy_dry.stdout)

        cancel_dry = repo.cli("cancel", "--dry-run")
        self.assertEqual(cancel_dry.returncode, 0, cancel_dry.stdout + cancel_dry.stderr)
        self.assertIn("never touched", cancel_dry.stdout)

    def test_revert_flow_restores_tree_and_keeps_published_tag(self) -> None:
        repo = self.repo()
        first = repo.cli("version", "--yes", "--no-push", "--no-watch")
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        repo.write("feature.txt", "regression\n")
        repo.commit_all("introduce regression")
        repo.write("docs/changelog/changelog-0.0.2.md", changelog_text("0.0.2"))
        second = repo.cli("version", "0.0.2", "--yes", "--no-push", "--no-watch")
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual(repo.git("tag", "--list").stdout.splitlines(), ["v0.0.1", "v0.0.2"])
        head_before = repo.git("rev-parse", "HEAD").stdout.strip()
        bad_tag_ref = repo.git("rev-parse", "v0.0.2").stdout.strip()
        bad_commit = repo.git("rev-parse", "v0.0.2^{}").stdout.strip()

        guard = repo.cli("revert", "0.0.2", "--to", "0.0.1", "--delete-tag", "--yes", "--no-push")
        self.assertNotEqual(guard.returncode, 0)
        self.assertIn("confirm-destructive", guard.stderr)
        self.assertEqual(repo.git("rev-parse", "HEAD").stdout.strip(), head_before)
        self.assertTrue((repo.root / "feature.txt").exists())

        dry = repo.cli("revert", "--dry-run")
        self.assertEqual(dry.returncode, 0, dry.stdout + dry.stderr)
        self.assertIn("v0.0.3", dry.stdout)
        self.assertIn("restore tree:     v0.0.1", dry.stdout)
        self.assertEqual(repo.git("rev-parse", "HEAD").stdout.strip(), head_before)

        revert = repo.cli("revert", "--yes", "--no-push", "--no-watch")
        self.assertEqual(revert.returncode, 0, revert.stdout + revert.stderr)
        self.assertEqual(repo.read("VERSION"), "0.0.3\n")
        self.assertIn("VERSION 0.0.3", repo.read("CMakeLists.txt"))
        self.assertFalse((repo.root / "feature.txt").exists())
        self.assertFalse((repo.root / "docs/changelog/changelog-0.0.2.md").exists())
        self.assertTrue((repo.root / "docs/changelog/changelog-0.0.3.md").is_file())
        parsed = parse_changelog_file(repo.root / "docs/changelog/changelog-0.0.3.md",
                                      expected_version="0.0.3")
        self.assertIn("Rollback to v0.0.1", parsed.title)
        tags = repo.git("tag", "--list").stdout.splitlines()
        self.assertIn("v0.0.1", tags)
        self.assertIn("v0.0.2", tags)
        self.assertIn("v0.0.3", tags)
        self.assertEqual(repo.git("cat-file", "-t", "v0.0.3").stdout.strip(), "tag")
        self.assertIn("rollback of v0.0.2", repo.git("log", "-1", "--pretty=%s").stdout)
        self.assertEqual(repo.git("status", "--porcelain").stdout.strip(), "")
        # Published v0.0.2 release tag and commit were not mutated.
        self.assertEqual(repo.git("rev-parse", "v0.0.2").stdout.strip(), bad_tag_ref)
        self.assertEqual(repo.git("rev-parse", "v0.0.2^{}").stdout.strip(), bad_commit)

    def test_revert_delete_tag_with_explicit_confirmation(self) -> None:
        repo = self.repo()
        repo.cli("version", "--yes", "--no-push", "--no-watch")
        repo.write("docs/changelog/changelog-0.0.2.md", changelog_text("0.0.2"))
        repo.cli("version", "0.0.2", "--yes", "--no-push", "--no-watch")
        result = repo.cli("revert", "0.0.2", "--to", "0.0.1", "--delete-tag",
                          "--confirm-destructive", "--yes", "--no-push", "--no-watch")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        tags = repo.git("tag", "--list").stdout.splitlines()
        self.assertEqual(sorted(tags), ["v0.0.1", "v0.0.3"])
        self.assertEqual(repo.read("VERSION"), "0.0.3\n")
