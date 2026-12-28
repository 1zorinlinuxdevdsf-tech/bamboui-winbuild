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
"""Shared release operations used by version, deploy, cancel and revert."""

from __future__ import annotations

import os
import re
import time
from dataclasses import dataclass
from pathlib import Path

from .changelog import Changelog, parse_changelog_file, parse_changelog_text
from .config import Config
from .errors import ChangelogError, GitError, UpError, VersionError
from .git import (allowed_dirty_paths, commit_sha, detect_repository, run_git,
                  tag_exists)
from .github import GitHubClient, get_token
from .state import missing_state
from .util import eprint, info
from .versioning import Version, next_version, parse_version, version_to_tag


@dataclass
class FileUpdate:
    path: Path
    relative: str
    old_content: str
    new_content: str


def read_version(root: Path, cfg: Config) -> tuple[str, Version]:
    path = cfg.version_file
    if not path.is_file():
        raise VersionError(f"version file not found: {path}")
    raw = path.read_text(encoding="utf-8").strip()
    try:
        parsed = parse_version(raw)
    except VersionError as exc:
        raise VersionError(f"{path}: {exc}") from exc
    return str(parsed), parsed


def _pattern_regex(pattern: str) -> re.Pattern[str]:
    if "{version}" not in pattern:
        raise UpError(f"version_files pattern must contain {{version}}: {pattern!r}")
    before, after = pattern.split("{version}", 1)
    return re.compile(re.escape(before) + r"([0-9]+\.[0-9]+\.[0-9]+)" + re.escape(after))


def plan_version_updates(root: Path, cfg: Config, target_version: str,
                         require_old: str | None = None) -> list[FileUpdate]:
    """Compute updates for VERSION and configured version_files."""
    updates: list[FileUpdate] = []
    version_path = cfg.version_file
    if not version_path.is_file():
        raise VersionError(f"version file not found: {version_path}")
    old_content = version_path.read_text(encoding="utf-8")
    old_version = old_content.strip()
    if require_old is not None and old_version != require_old:
        raise VersionError(
            f"{version_path}: contains {old_version!r} but VERSION says {require_old!r}"
        )
    try:
        parse_version(old_version)
    except VersionError as exc:
        raise VersionError(f"{version_path}: {exc}") from exc
    new_content = target_version + "\n"
    updates.append(FileUpdate(
        path=version_path,
        relative=version_path.relative_to(root).as_posix(),
        old_content=old_content,
        new_content=new_content,
    ))
    for entry in cfg.version_files:
        path = (root / entry["path"]).resolve()
        if not path.is_file():
            raise UpError(f"configured version file not found: {entry['path']}")
        old = path.read_text(encoding="utf-8")
        regex = _pattern_regex(entry["pattern"])
        matches = list(regex.finditer(old))
        if len(matches) != 1:
            raise UpError(
                f"{entry['path']}: pattern {entry['pattern']!r} matched {len(matches)} time(s), expected 1"
            )
        found = matches[0].group(1)
        try:
            parse_version(found)
        except VersionError as exc:
            raise VersionError(f"{entry['path']}: matched invalid version {found!r}: {exc}") from exc
        if require_old is not None and found != require_old:
            raise VersionError(
                f"{entry['path']}: has version {found} but VERSION says {require_old}; "
                "synchronize the version files first"
            )
        new = old[:matches[0].start(1)] + target_version + old[matches[0].end(1):]
        updates.append(FileUpdate(
            path=path,
            relative=path.relative_to(root).as_posix(),
            old_content=old,
            new_content=new,
        ))
    return updates


def apply_updates(updates: list[FileUpdate]) -> None:
    for update in updates:
        update.path.write_text(update.new_content, encoding="utf-8")


def restore_updates(updates: list[FileUpdate]) -> None:
    for update in updates:
        try:
            update.path.write_text(update.old_content, encoding="utf-8")
        except OSError:
            pass


def summarize_update(update: FileUpdate) -> str:
    return update.relative


def validate_changelog_for(version: str, cfg: Config) -> Changelog:
    path = cfg.changelog_path_for(version)
    if not path.is_file():
        raise ChangelogError(
            f"missing changelog for {version}: {path.relative_to(cfg.root).as_posix()} "
            f"(scaffold it with './up changelog --version {version}')"
        )
    return parse_changelog_file(path, expected_version=version)


def check_release_dirty_tree(root: Path, cfg: Config, version: str,
                             allow_dirty: bool) -> list[str]:
    changelog_rel = cfg.changelog_relative(version)
    unexpected = allowed_dirty_paths(root, [changelog_rel])
    if unexpected and not allow_dirty:
        raise GitError(
            "working tree is dirty outside the release changelog: "
            + ", ".join(unexpected)
            + " (commit/stash them or pass --allow-dirty)"
        )
    if unexpected and allow_dirty:
        eprint("warning: --allow-dirty set; these changes will NOT be included in the release commit:")
        for path in unexpected:
            eprint(f"  {path}")
    return unexpected


def stage_paths(root: Path, paths: list[str]) -> None:
    run_git(root, "add", "--", *paths)


def make_release_commit(root: Path, cfg: Config, target_version: str,
                        updates: list[FileUpdate], message: str,
                        tag_message: str | None = None) -> tuple[str, str]:
    """Apply file updates, stage them plus the changelog, commit and tag."""
    tag = version_to_tag(target_version, cfg.tag_prefix)
    if tag_exists(root, tag):
        raise GitError(f"tag {tag} already exists")
    changelog_rel = cfg.changelog_relative(target_version)
    changelog_path = cfg.changelog_path_for(target_version)
    if not changelog_path.is_file():
        raise ChangelogError(f"missing changelog file: {changelog_path}")
    changelog = parse_changelog_file(changelog_path, expected_version=target_version)
    apply_updates(updates)
    paths = [u.relative for u in updates]
    if changelog_rel not in paths:
        paths.append(changelog_rel)
    try:
        stage_paths(root, paths)
        run_git(root, "commit", "-m", message)
    except Exception:
        restore_updates(updates)
        run_git(root, "reset", "-q", "--", *paths, check=False)
        raise
    tag_msg = tag_message or f"Release {tag}\n\n{changelog.title}"
    try:
        run_git(root, "tag", "-a", tag, "-m", tag_msg)
    except Exception:
        # Keep the commit but surface the failure clearly.
        raise
    return tag, commit_sha(root)


def push_atomic(root: Path, branch: str, tag: str) -> None:
    run_git(
        root,
        "push",
        "--atomic",
        "origin",
        f"HEAD:refs/heads/{branch}",
        f"refs/tags/{tag}",
    )


def watch_release_run(root: Path, cfg: Config, sha: str, workflow: str | None = None,
                      timeout: int = 1800) -> dict:
    """Wait for the release workflow run associated with a pushed commit."""
    repository = detect_repository(root, str(cfg.get("github.repository", "auto")))
    client = GitHubClient(repository)
    workflow_name = workflow or str(cfg.require("release_workflow"))
    info(f"Waiting for workflow {workflow_name} on {repository} (commit {sha[:12]})...")
    deadline = time.monotonic() + 90
    run: dict | None = None
    while True:
        try:
            runs = client.list_workflow_runs(workflow_name, per_page=20, event="push")
        except Exception as exc:
            # Watching is optional; do not hide that we could not observe it.
            raise UpError(
                f"pushed, but could not query workflow runs for {workflow_name}: {exc}"
            ) from exc
        matches = [
            r for r in runs
            if str(r.get("head_sha", "")) == sha
            and str(r.get("event", "")) in ("push", "")
        ]
        if matches:
            run = max(matches, key=lambda r: int(r.get("id", 0)))
            break
        if time.monotonic() >= deadline:
            raise UpError(
                f"pushed {sha[:12]}, but no push run of {workflow_name} appeared within 90s; "
                "check GitHub Actions permissions/workflow triggers"
            )
        time.sleep(3)
    run_id = int(run.get("id", 0))
    info(f"Workflow run: {client.run_url(run)}")
    completed = client.wait_for_run(run_id, timeout=timeout)
    conclusion = completed.get("conclusion")
    if conclusion != "success":
        raise UpError(f"release workflow run {run_id} finished with conclusion: {conclusion}")
    info(f"Release workflow succeeded: {client.run_url(completed)}")
    return completed


def repository_client(root: Path, cfg: Config) -> tuple[GitHubClient, str]:
    repository = detect_repository(root, str(cfg.get("github.repository", "auto")))
    client = GitHubClient(repository)
    return client, repository
