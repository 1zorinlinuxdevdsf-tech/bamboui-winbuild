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
"""up revert [version]: safe rollback, restoring a previous release tree as a new release.

Default: restore the tracked tree of --to (or the previous release tag) on top
of the current branch, bump to the next odometer version, add a rollback
changelog, commit, tag, push atomically, mark the bad GitHub release as
yanked/reverted and optionally unpublish it or delete its tag (both require
explicit confirmation). Published tags/commits are never rewritten.
"""

from __future__ import annotations

import os
import re
from typing import Any

from ..changelog import parse_changelog_text, scaffold_changelog
from ..config import load_config
from ..errors import ChangelogError, GitError, UpError
from ..git import (commit_sha, list_tags, resolve_default_branch, run_git,
                   status_entries, tag_exists)
from ..operations import (FileUpdate, apply_updates, push_atomic,
                          read_version, repository_client, watch_release_run)
from ..util import (info, prompt_confirm, require_destructive_confirmation,
                    resolve_cli_root)
from ..versioning import (next_version, parse_version, tag_to_version,
                          version_to_tag)


def register(sub: Any) -> None:
    parser = sub.add_parser(
        "revert",
        help="roll back a bad release by restoring an earlier tree as a new release version",
    )
    parser.add_argument("version", nargs="?", help="bad release version to revert (defaults to VERSION)")
    parser.add_argument("--to", help="release version whose tree to restore (default: previous release tag)")
    parser.add_argument("--unpublish", action="store_true",
                        help="delete the GitHub release object for the bad version (requires --confirm-destructive)")
    parser.add_argument("--delete-tag", action="store_true",
                        help="delete the bad release tag locally and on origin (requires --confirm-destructive)")
    parser.add_argument("--confirm-destructive", action="store_true",
                        help="explicit confirmation for --unpublish / --delete-tag")
    parser.add_argument("--dry-run", action="store_true", help="print the rollback plan without changing anything")
    parser.add_argument("--yes", "-y", action="store_true", help="skip the interactive rollback prompt")
    parser.add_argument("--no-push", action="store_true",
                        help="rollback locally only; skips pushing, release marking and remote tag deletion")
    parser.add_argument("--no-watch", action="store_true", help="do not wait for the release workflow after pushing")
    parser.add_argument("--message", help="commit message (default: chore(release): <new tag> (rollback of <bad tag>))")
    parser.add_argument("--watch-timeout", type=int,
                        default=int(os.environ.get("UP_WATCH_TIMEOUT", "1800")))
    parser.set_defaults(func=run)


def _git_show(root: Any, tag: str, relative: str) -> str:
    proc = run_git(root, "show", f"{tag}:{relative}")
    return proc.stdout


def _plan_updates_from_tag(root: Any, cfg: Any, target_tag: str, new_version: str) -> list[FileUpdate]:
    updates: list[FileUpdate] = []
    version_rel = cfg.version_file.resolve().relative_to(cfg.root.resolve()).as_posix()
    old_version_text = _git_show(root, target_tag, version_rel)
    old_version = old_version_text.strip()
    parse_version(old_version)
    updates.append(FileUpdate(
        path=cfg.version_file,
        relative=version_rel,
        old_content=old_version_text,
        new_content=new_version + "\n",
    ))
    for entry in cfg.version_files:
        relative = entry["path"]
        old = _git_show(root, target_tag, relative)
        pattern = entry["pattern"]
        before, after = pattern.split("{version}", 1)
        regex = re.compile(re.escape(before) + r"([0-9]+\.[0-9]+\.[0-9]+)" + re.escape(after))
        matches = list(regex.finditer(old))
        if len(matches) != 1:
            raise UpError(f"{relative}: version pattern matched {len(matches)} times in {target_tag}, expected 1")
        found = matches[0].group(1)
        parse_version(found)
        new = old[:matches[0].start(1)] + new_version + old[matches[0].end(1):]
        updates.append(FileUpdate(
            path=(cfg.root / relative).resolve(),
            relative=relative,
            old_content=old,
            new_content=new,
        ))
    return updates


def _rollback_changelog(new_version: str, bad_tag: str, target_tag: str) -> str:
    template = scaffold_changelog(
        new_version,
        f"Rollback to {target_tag}",
        license_comment=True,
    )
    # Replace the scaffold bullets with concrete rollback notes while keeping
    # the exact protocol format (validated below).
    lines = template.splitlines()
    out: list[str] = []
    section = "title"
    for line in lines:
        stripped = line.strip()
        if stripped.startswith("## "):
            section = stripped
            out.append(line)
            continue
        if stripped.startswith("### "):
            section = stripped
            out.append(line)
            continue
        if stripped == "<!-- extended -->":
            section = "marker"
            out.append(line)
            continue
        if line.startswith("- "):
            if section == "## Summary of changes":
                out.append(f"- Restores the source tree of {target_tag} as a new release after issues in {bad_tag}.")
            elif section == "## Bugs fixed / PRs accepted":
                out.append(f"- Reverts regressions introduced up to {bad_tag}; the previous good tree is {target_tag}.")
            elif section.startswith("### "):
                existing = [l for l in out if l.startswith("- ")]
                if not existing or existing[-1].startswith("- Reverts regressions") or existing[-1].startswith("- Restores the source tree"):
                    out.append(f"- Restored every tracked file from tag {target_tag}.")
                    out.append(f"- Published a new version instead of rewriting history; marked {bad_tag} as yanked/reverted.")
            continue
        out.append(line)
    result = "\n".join(out)
    if not result.endswith("\n"):
        result += "\n"
    parse_changelog_text(result, expected_version=new_version, source="<rollback changelog>")
    return result


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    current_str, current = read_version(root, cfg)
    if args.version:
        bad_version = str(parse_version(args.version))
        bad_tag = version_to_tag(bad_version, cfg.tag_prefix)
    else:
        bad_version = current_str
        bad_tag = version_to_tag(bad_version, cfg.tag_prefix)

    if args.to:
        target_str = str(parse_version(args.to))
        target_tag = version_to_tag(target_str, cfg.tag_prefix)
    else:
        candidates: list[tuple[tuple[int, int, int], str, str]] = []
        for tag in list_tags(root):
            if not tag.startswith(cfg.tag_prefix):
                continue
            try:
                parsed = parse_version(tag_to_version(tag, cfg.tag_prefix))
            except Exception:
                continue
            bad_parsed = parse_version(bad_version)
            if ((parsed.major, parsed.minor, parsed.patch)
                    < (bad_parsed.major, bad_parsed.minor, bad_parsed.patch)):
                candidates.append(((parsed.major, parsed.minor, parsed.patch), str(parsed), tag))
        if not candidates:
            raise UpError(
                f"no previous release tag found before {bad_version}; pass --to <version> explicitly"
            )
        candidates.sort(reverse=True)
        _, target_str, target_tag = candidates[0]

    if target_tag == bad_tag:
        raise UpError("rollback target must differ from the bad release")
    if not tag_exists(root, target_tag):
        raise UpError(f"rollback target tag {target_tag} not found locally (run 'git fetch --tags')")

    new_str = next_version(current)
    new_tag = version_to_tag(new_str, cfg.tag_prefix)
    if tag_exists(root, new_tag) or cfg.changelog_path_for(new_str).exists():
        raise UpError(f"rollback version {new_str} already exists (tag or changelog); cannot reuse it")

    if status_entries(root):
        raise GitError("working tree must be clean before 'up revert' (commit or stash changes first)")

    updates = _plan_updates_from_tag(root, cfg, target_tag, new_str)
    changelog_text = _rollback_changelog(new_str, bad_tag, target_tag)
    changelog_rel = cfg.changelog_relative(new_str)
    message = args.message or f"chore(release): {new_tag} (rollback of {bad_tag})"
    tag_message = f"Release {new_tag}\n\nRollback to {target_tag} (reverts {bad_tag})"

    destructive = args.unpublish or args.delete_tag
    if args.dry_run:
        info("Revert plan (dry run)")
        info(f"  bad release:      {bad_tag}")
        info(f"  restore tree:     {target_tag}")
        info(f"  new version:      {new_str} (tag {new_tag})")
        info(f"  changelog:        {changelog_rel} (new rollback changelog)")
        info("  version files:    " + ", ".join(u.relative for u in updates))
        info(f"  commit:           {message}")
        info(f"  annotated tag:    {new_tag}")
        info(f"  mark bad release: {'unpublish (delete GitHub release)' if args.unpublish else 'yanked/reverted note in release body'}")
        if args.delete_tag:
            info(f"  delete tag:       {bad_tag} (local and origin, explicit confirmation required)")
        info(f"  push:             {'no (--no-push)' if args.no_push else 'atomic push of branch + new tag'}")
        return 0

    summary = (
        f"Rollback {bad_tag} to {target_tag} as new release {new_tag}\n"
        f"  changelog: {changelog_rel}\n"
        f"  mark bad release: {'unpublish' if args.unpublish else 'yanked/reverted note'}\n"
        f"  delete tag: {'yes' if args.delete_tag else 'no'}\n"
        f"  push: {'no (--no-push)' if args.no_push else 'atomic push'}"
    )
    if args.no_push:
        prompt_confirm(summary, args.yes)
    else:
        prompt_confirm(summary, args.yes)
    if destructive:
        require_destructive_confirmation(
            f"Destructive action requested for {bad_tag}.",
            args.yes,
            args.confirm_destructive,
            bad_tag,
        )

    # Restore tracked files to the target tag, then bump version + changelog.
    run_git(root, "read-tree", "--reset", "-u", target_tag)
    apply_updates(updates)
    changelog_path = cfg.changelog_path_for(new_str)
    changelog_path.parent.mkdir(parents=True, exist_ok=True)
    changelog_path.write_text(changelog_text, encoding="utf-8")
    # Sanity: version files are now synchronized with the new version.
    if cfg.version_file.read_text(encoding="utf-8").strip() != new_str:
        raise UpError("internal error: VERSION was not updated after restoring the tree")
    run_git(root, "add", "-A")
    try:
        run_git(root, "commit", "-m", message)
        run_git(root, "tag", "-a", new_tag, "-m", tag_message)
    except Exception:
        # Leave the tree as-is for inspection; report the failure.
        raise
    sha = commit_sha(root)
    info(f"Created rollback commit {sha[:12]} and annotated tag {new_tag}")

    if args.no_push:
        if args.delete_tag:
            run_git(root, "tag", "-d", bad_tag, check=False)
            info(f"Deleted local tag {bad_tag} (remote tag untouched because of --no-push).")
        info("Not pushing (--no-push); GitHub release was not modified.")
        return 0

    client, repository = repository_client(root, cfg)
    client.require_token()
    branch = resolve_default_branch(root, str(cfg.get("default_branch", "auto")),
                                    allow_network=True, client=client)
    try:
        push_atomic(root, branch, new_tag)
    except Exception as exc:
        raise UpError(
            f"{exc}\nLocal rollback commit {sha[:12]} and tag {new_tag} exist but the atomic push failed."
        ) from exc
    info(f"Pushed {new_tag} atomically to origin/{branch}")

    # Mark, unpublish or delete the bad release after the new release is pushed.
    bad_release = client.get_release_by_tag(bad_tag)
    if bad_release is None:
        info(f"No GitHub release object found for {bad_tag} (tag-only release?); nothing to mark.")
    elif args.unpublish:
        client.delete_release(int(bad_release.get("id", 0)))
        info(f"Unpublished GitHub release for {bad_tag} (tag kept unless --delete-tag).")
    else:
        body = str(bad_release.get("body") or "")
        marker = "Yanked / reverted"
        if marker not in body:
            warning = (
                f"> **{marker}** — This release was rolled back by **{new_tag}** "
                f"(restores {target_tag}). Prefer {new_tag}.\n\n"
            )
            client.update_release(int(bad_release.get("id", 0)), {"body": warning + body})
            info(f"Marked GitHub release {bad_tag} as yanked/reverted (replaced by {new_tag}).")
        else:
            info(f"GitHub release {bad_tag} is already marked yanked/reverted.")

    if args.delete_tag:
        run_git(root, "push", "origin", f":refs/tags/{bad_tag}")
        run_git(root, "tag", "-d", bad_tag, check=False)
        info(f"Deleted tag {bad_tag} locally and on origin.")

    if not args.no_watch:
        watch_release_run(root, cfg, sha, timeout=args.watch_timeout)
    else:
        info("Not watching the release workflow (--no-watch).")
    return 0
