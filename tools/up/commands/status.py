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
"""up status: show version, changelog, git, docs sync and release state."""

from __future__ import annotations

import json
import os
from typing import Any

from ..changelog import parse_changelog_file, validate_changelog_dir
from ..config import load_config
from ..errors import UpError
from ..git import (current_branch, detect_repository, resolve_default_branch,
                   short_status, status_entries, tag_exists)
from ..github import GitHubClient, get_token
from ..operations import read_version
from ..state import read_state_file
from ..util import info, json_ready, resolve_cli_root
from ..versioning import next_version, version_to_tag


def register(sub: Any) -> None:
    parser = sub.add_parser("status", help="show repository, version, changelog, docs sync and release state")
    parser.add_argument("--json", action="store_true", help="machine-readable JSON output")
    parser.add_argument("--offline", action="store_true", help="do not call the GitHub API")
    parser.set_defaults(func=run)


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    data: dict[str, Any] = {"root": str(root), "config": str(cfg.path)}
    errors: list[str] = []

    try:
        repository = detect_repository(root, str(cfg.get("github.repository", "auto")))
        data["repository"] = repository
    except Exception as exc:
        repository = None
        data["repository"] = None
        data["repository_error"] = str(exc)

    data["branch"] = current_branch(root)
    data["default_branch"] = resolve_default_branch(
        root,
        str(cfg.get("default_branch", "auto")),
        allow_network=not args.offline,
        client=None,
    )
    data["tag_prefix"] = cfg.tag_prefix
    data["workflow"] = {
        "release": cfg.get("release_workflow"),
        "docs": cfg.get("docs.workflow"),
    }
    data["changelog_url"] = cfg.get("changelog_url")

    try:
        version_str, parsed = read_version(root, cfg)
        data["version"] = version_str
        data["next_version"] = next_version(parsed)
        next_path = cfg.changelog_path_for(data["next_version"])
        next_info: dict[str, Any] = {
            "version": data["next_version"],
            "path": next_path.relative_to(root).as_posix(),
            "exists": next_path.is_file(),
            "valid": False,
        }
        if next_path.is_file():
            try:
                parsed_cl = parse_changelog_file(next_path, expected_version=data["next_version"])
                next_info["valid"] = True
                next_info["title"] = parsed_cl.title
            except Exception as exc:
                next_info["error"] = str(exc)
        data["next_changelog"] = next_info
        try:
            changelogs = validate_changelog_dir(cfg.changelog_dir)
            data["changelogs"] = [
                {"version": c.version, "title": c.title, "path": c.path.relative_to(root).as_posix()}
                for c in changelogs
            ]
        except Exception as exc:
            data["changelogs_error"] = str(exc)
            data["changelogs"] = []
    except Exception as exc:
        data["version_error"] = str(exc)

    entries = status_entries(root)
    data["working_tree"] = {"clean": not entries, "changes": [p for _c, p in entries]}

    state_file_rel = str(cfg.get("docs.state_file"))
    local_state = read_state_file(cfg.state_file, strict=False)
    data["docs_sync"] = {
        "state_file": state_file_rel,
        "local": local_state.to_dict(),
        "remote": None,
        "remote_error": None,
    }
    if repository and not args.offline:
        client = GitHubClient(repository)
        try:
            branch = data["default_branch"]
            if args.offline is False and client.token:
                try:
                    branch = client.get_default_branch()
                    data["default_branch"] = branch
                except Exception:
                    pass
            remote_state = client.read_state(branch, state_file_rel)
            data["docs_sync"]["remote"] = remote_state.to_dict()
            if repository and client.token:
                try:
                    active = client.active_runs(str(cfg.get("release_workflow")))
                    data["active_release_runs"] = [
                        {"id": r.get("id"), "status": r.get("status"), "url": client.run_url(r)}
                        for r in active
                    ]
                except Exception as exc:
                    data["active_release_runs_error"] = str(exc)
                try:
                    releases = client.list_releases(per_page=10)
                    data["latest_release"] = next(
                        ({"tag": r.get("tag_name"), "draft": r.get("draft"), "name": r.get("name"),
                          "published_at": r.get("published_at")}
                         for r in releases if not r.get("draft")),
                        None,
                    )
                except Exception as exc:
                    data["latest_release_error"] = str(exc)
        except Exception as exc:
            data["docs_sync"]["remote_error"] = str(exc)

    if args.json:
        print(json.dumps(json_ready(data), ensure_ascii=False, indent=2))
        return 0

    info("BamboUI up status")
    repo_label = data.get("repository") or f"unresolved ({data.get('repository_error')})"
    info(f"  repository: {repo_label}")
    info(f"  root:       {root}")
    info(f"  branch:     {data.get('branch')} (default: {data.get('default_branch')}, tag prefix: {cfg.tag_prefix})")
    if "version" in data:
        info(f"  version:    {data['version']} (next: {data['next_version']}, tag {version_to_tag(data['next_version'], cfg.tag_prefix)})")
        nc = data["next_changelog"]
        state = "valid: " + nc.get("title", "") if nc["valid"] else ("missing" if not nc["exists"] else f"invalid: {nc.get('error')}")
        info(f"  next changelog: {nc['path']} ({state})")
        info(f"  changelogs: {len(data.get('changelogs', []))} valid")
        if data.get("changelogs_error"):
            info(f"  changelog error: {data['changelogs_error']}")
    else:
        info(f"  version error: {data.get('version_error')}")
    wt = data["working_tree"]
    wt_label = "clean" if wt["clean"] else f"{len(wt['changes'])} change(s)"
    info(f"  working tree: {wt_label}")
    local = data["docs_sync"]["local"]
    info(f"  docs sync (local {state_file_rel}): {'enabled' if local.get('enabled') else 'disabled'}"
         + (f" ({local.get('reason')})" if local.get("reason") else ""))
    remote = data["docs_sync"]["remote"]
    if remote is not None:
        info(f"  docs sync (remote): {'enabled' if remote.get('enabled') else 'disabled'}"
             + (f" ({remote.get('reason')})" if remote.get("reason") else ""))
    elif data["docs_sync"]["remote_error"]:
        info(f"  docs sync (remote): unavailable ({data['docs_sync']['remote_error']})")
    elif args.offline:
        info("  docs sync (remote): skipped (--offline)")
    if "latest_release" in data:
        rel = data["latest_release"]
        info(f"  latest release: {rel['tag'] if rel else 'none'}")
    if "active_release_runs" in data:
        info(f"  active release runs: {len(data['active_release_runs'])}")
    return 0
