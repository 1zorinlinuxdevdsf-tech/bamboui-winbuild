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
"""up version: validate the next changelog, bump, commit, tag and push atomically."""

from __future__ import annotations

import os
from typing import Any

from ..config import load_config
from ..errors import UpError, VersionError
from ..git import (current_branch, detect_repository, resolve_default_branch,
                   tag_exists, commit_sha)
from ..operations import (apply_updates, check_release_dirty_tree,
                          make_release_commit, plan_version_updates,
                          push_atomic, validate_changelog_for, watch_release_run)
from ..util import info, prompt_confirm, resolve_cli_root
from ..versioning import next_version, parse_version, version_to_tag


def register(sub: Any) -> None:
    parser = sub.add_parser(
        "version",
        help="validate the next changelog, bump versions, commit, tag and push a release",
    )
    parser.add_argument("version", nargs="?", help="explicit target version (defaults to the next odometer version)")
    parser.add_argument("--dry-run", action="store_true", help="validate and print the plan without changing anything")
    parser.add_argument("--yes", "-y", action="store_true", help="skip the interactive confirmation")
    parser.add_argument("--no-push", action="store_true", help="commit and tag locally without pushing")
    parser.add_argument("--no-watch", action="store_true", help="do not wait for the release workflow after pushing")
    parser.add_argument("--allow-dirty", action="store_true",
                        help="allow unrelated dirty files (they are left out of the release commit)")
    parser.add_argument("--message", help="release commit message (default: chore(release): <tag>)")
    parser.add_argument("--watch-timeout", type=int,
                        default=int(os.environ.get("UP_WATCH_TIMEOUT", "1800")),
                        help="seconds to wait for the release workflow (default 1800)")
    parser.set_defaults(func=run)


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    from ..operations import read_version

    current_str, current = read_version(root, cfg)
    target_str = str(parse_version(args.version)) if args.version else next_version(current)
    target = parse_version(target_str)
    if (target.major, target.minor, target.patch) <= (current.major, current.minor, current.patch):
        raise VersionError(f"target version {target} must be greater than current version {current}")
    tag = version_to_tag(target, cfg.tag_prefix)
    if tag_exists(root, tag):
        raise UpError(f"tag {tag} already exists locally; choose another version or delete the tag")
    changelog = validate_changelog_for(target_str, cfg)
    check_release_dirty_tree(root, cfg, target_str, args.allow_dirty)
    updates = plan_version_updates(root, cfg, target_str, require_old=current_str)
    branch = resolve_default_branch(
        root,
        str(cfg.get("default_branch", "auto")),
        allow_network=not args.no_push,
    )
    # Without network/auth, fall back to the current branch when --no-push/dry-run.
    branch_label = branch
    message = args.message or f"chore(release): {tag}"
    watch = not args.no_watch and not args.no_push
    changelog_rel = cfg.changelog_relative(target_str)

    if args.dry_run:
        info("Release plan (dry run)")
        info(f"  repository root: {root}")
        info(f"  current version: {current_str}")
        info(f"  target version:  {target_str} (tag {tag})")
        info(f"  changelog:       {changelog_rel} (valid: {changelog.title})")
        info("  version files:")
        for update in updates:
            info(f"    {update.relative}: updated to {target_str}")
        info(f"  commit:          {message}")
        info(f"  annotated tag:   {tag}")
        if args.no_push:
            info("  push:            skipped (--no-push)")
        else:
            info(f"  push:            git push --atomic origin HEAD:refs/heads/{branch_label} refs/tags/{tag}")
        info(f"  watch workflow:  {'no' if not watch else cfg.require('release_workflow')}")
        return 0

    summary = (
        f"Release {tag} ({current_str} -> {target_str})\n"
        f"  changelog: {changelog_rel} — {changelog.title}\n"
        f"  files: {', '.join(u.relative for u in updates)}\n"
        f"  commit: {message}\n"
        f"  tag: {tag}\n"
        f"  push: {'no (--no-push)' if args.no_push else f'atomic to origin/{branch_label} + tag'}"
    )
    prompt_confirm(summary, args.yes)

    tag_name, sha = make_release_commit(
        root, cfg, target_str, updates, message,
        tag_message=f"Release {tag}\n\n{changelog.title}",
    )
    info(f"Created commit {sha[:12]} and annotated tag {tag_name}")
    if args.no_push:
        info("Not pushing (--no-push).")
        info(f"To push later: git push --atomic origin HEAD:refs/heads/{branch} refs/tags/{tag}")
        return 0

    try:
        push_atomic(root, branch, tag_name)
    except Exception as exc:
        raise UpError(
            f"{exc}\nLocal commit {sha[:12]} and tag {tag_name} were created but the atomic push failed. "
            f"Retry with: git push --atomic origin HEAD:refs/heads/{branch} refs/tags/{tag_name}"
        ) from exc
    info(f"Pushed {tag_name} atomically to origin/{branch}")

    if watch:
        watch_release_run(root, cfg, sha, timeout=args.watch_timeout)
    else:
        info("Not watching the release workflow (--no-watch).")
    return 0


def current_version_text(root, cfg) -> str:
    from ..operations import read_version

    value, _parsed = read_version(root, cfg)
    return value
