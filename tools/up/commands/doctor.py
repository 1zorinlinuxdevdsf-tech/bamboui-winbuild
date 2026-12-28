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
"""up doctor: check repository, version sync, changelogs, tooling and docs sync state."""

from __future__ import annotations

import json
import shutil
import sys
from pathlib import Path
from typing import Any

from ..changelog import parse_changelog_file, validate_changelog_dir
from ..config import load_config
from ..errors import UpError
from ..git import (detect_repository, is_git_repo, resolve_default_branch,
                   status_entries)
from ..github import GitHubClient, get_token
from ..operations import plan_version_updates, read_version
from ..state import parse_state_text, read_state_file
from ..util import info, resolve_cli_root
from ..versioning import next_version


def register(sub: Any) -> None:
    parser = sub.add_parser("doctor", help="check repository, versioning, changelog and docs sync health")
    parser.add_argument("--offline", action="store_true", help="skip GitHub API checks")
    parser.add_argument("--json", action="store_true", help="machine-readable JSON output")
    parser.set_defaults(func=run)


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    checks: list[dict[str, str]] = []

    def add(name: str, status: str, detail: str = "") -> None:
        checks.append({"name": name, "status": status, "detail": detail})

    if sys.version_info >= (3, 9):
        add("python", "ok", f"{sys.version_info.major}.{sys.version_info.minor}.{sys.version_info.micro}")
    else:
        add("python", "fail", "Python 3.9+ is required")

    if shutil.which("git"):
        add("git", "ok", shutil.which("git") or "git")
    else:
        add("git", "fail", "git not found on PATH")

    cfg = None
    if is_git_repo(root):
        add("git-repository", "ok", str(root))
    else:
        add("git-repository", "fail", f"{root} is not a git repository")

    try:
        cfg = load_config(root)
        add("config", "ok", str(cfg.path))
    except Exception as exc:
        add("config", "fail", str(exc))
        return _finish(checks, args.json)

    version_str = None
    try:
        version_str, parsed = read_version(root, cfg)
        add("version-file", "ok", f"{cfg.version_file.name} = {version_str} (next {next_version(parsed)})")
    except Exception as exc:
        add("version-file", "fail", str(exc))
    if version_str:
        try:
            updates = plan_version_updates(root, cfg, version_str, require_old=version_str)
            add("version-files-sync", "ok", ", ".join(u.relative for u in updates[1:]) or "no extra version_files configured")
        except Exception as exc:
            add("version-files-sync", "fail", str(exc))

    try:
        if not cfg.changelog_dir.is_dir():
            raise UpError(f"changelog directory missing: {cfg.changelog_dir}")
        add("changelog-dir", "ok", str(cfg.changelog_dir))
        try:
            changelogs = validate_changelog_dir(cfg.changelog_dir)
            add("changelogs", "ok", f"{len(changelogs)} valid changelog(s)")
        except Exception as exc:
            add("changelogs", "fail", str(exc))
        if version_str:
            nxt = next_version(version_str)
            next_path = cfg.changelog_path_for(nxt)
            if next_path.is_file():
                try:
                    cl = parse_changelog_file(next_path, expected_version=nxt)
                    add("next-changelog", "ok", f"{cfg.changelog_relative(nxt)} valid ({cl.title})")
                except Exception as exc:
                    add("next-changelog", "fail", str(exc))
            else:
                add("next-changelog", "warn", f"{cfg.changelog_relative(nxt)} not written yet (scaffold with './up changelog')")
    except Exception as exc:
        add("changelog-dir", "fail", str(exc))

    try:
        detect_repository(root, str(cfg.get("github.repository", "auto")))
        add("repository-detection", "ok", "owner/repo detected")
    except Exception as exc:
        add("repository-detection", "warn", str(exc))

    try:
        state_raw_path = cfg.state_file
        if not state_raw_path.is_file():
            add("docs-state-file", "warn", f"missing {state_raw_path.name}; docs sync fails closed (disabled)")
        else:
            state = read_state_file(state_raw_path, strict=True)
            add("docs-state-file", "ok",
                f"{state_raw_path.name}: {'enabled' if state.enabled else 'disabled'}"
                + (f" ({state.reason})" if state.reason else ""))
    except Exception as exc:
        add("docs-state-file", "fail", str(exc))

    for tool_name, required in (("gh", False), ("npm", False), ("npx", False), ("wrangler", False)):
        found = shutil.which(tool_name)
        if found:
            add(f"tool:{tool_name}", "ok", found)
        else:
            add(f"tool:{tool_name}", "ok" if not required else "fail",
                f"{tool_name} not found" + ("" if tool_name == "wrangler" else " (optional for core commands)"))
            last = checks[-1]
            if tool_name in ("npm", "npx", "gh") and not found:
                last["status"] = "warn"
                last["detail"] = f"{tool_name} not found (optional; needed for docs/CLI workflows)"

    token = get_token()
    add("github-auth", "ok" if token else "warn",
        "token available" if token else "no UP_GITHUB_TOKEN/GITHUB_TOKEN/GH_TOKEN or gh auth")

    if not args.offline:
        try:
            repository = detect_repository(root, str(cfg.get("github.repository", "auto")))
            client = GitHubClient(repository)
            branch = client.get_default_branch()
            remote_state = client.read_state(branch, str(cfg.get("docs.state_file")))
            add("docs-sync-remote", "ok",
                f"{repository}@{branch}: {'enabled' if remote_state.enabled else 'disabled'}")
            add("default-branch", "ok", branch)
        except Exception as exc:
            add("github-api", "warn", str(exc))

    return _finish(checks, args.json)


def _finish(checks: list[dict[str, str]], as_json: bool) -> int:
    failures = [c for c in checks if c["status"] == "fail"]
    warnings = [c for c in checks if c["status"] == "warn"]
    if as_json:
        print(json.dumps({"checks": checks, "ok": not failures,
                          "failures": len(failures), "warnings": len(warnings)},
                         ensure_ascii=False, indent=2))
    else:
        for check in checks:
            info(f"[{check['status']:4}] {check['name']}: {check['detail']}")
        info(f"doctor: {len(failures)} failure(s), {len(warnings)} warning(s)")
    return 1 if failures else 0
