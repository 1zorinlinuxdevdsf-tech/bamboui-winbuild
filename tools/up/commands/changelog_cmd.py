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
"""up changelog: scaffold, validate, extract and list changelog files."""

from __future__ import annotations

from typing import Any

from ..changelog import (changelog_to_dict, parse_changelog_file,
                         release_body, scaffold_changelog,
                         validate_changelog_dir)
from ..config import load_config
from ..errors import ChangelogError, UpError
from ..operations import read_version
from ..util import info, resolve_cli_root
from ..versioning import next_version, parse_version
import json
import sys
from pathlib import Path


def register(sub: Any) -> None:
    parser = sub.add_parser(
        "changelog",
        help="scaffold, validate, extract or list changelog files (docs/changelog/changelog-<version>.md)",
    )
    parser.add_argument("action", nargs="?", choices=["scaffold", "new", "validate", "extract", "list", "title"],
                        default="scaffold", help="action (default: scaffold)")
    parser.add_argument("version", nargs="?", help="version (default: next version for scaffold, current for others)")
    parser.add_argument("--version", dest="version_opt", help="explicit version")
    parser.add_argument("--title", default="Release title", help="release title for scaffold")
    parser.add_argument("--force", action="store_true", help="overwrite an existing scaffold file")
    parser.add_argument("--all", action="store_true", help="validate every changelog file")
    parser.add_argument("--format", choices=["release", "web", "json"], default="release")
    parser.add_argument("--output", help="write extract output to a file")
    parser.add_argument("--json", action="store_true", help="JSON output where supported")
    parser.set_defaults(func=run)


def _version_arg(args: Any, cfg: Any) -> str:
    explicit = args.version_opt or args.version
    if explicit:
        return str(parse_version(explicit))
    current, _parsed = read_version(Path(cfg.root), cfg)
    return next_version(current)


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    action = args.action
    if action in ("scaffold", "new"):
        version = _version_arg(args, cfg)
        path = cfg.changelog_path_for(version)
        if path.exists() and not args.force:
            raise ChangelogError(f"{path} already exists (pass --force to overwrite)")
        text = scaffold_changelog(version, args.title)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        info(f"Scaffolded {path.relative_to(root).as_posix()} for {version}")
        info("Edit the summary, bug fixes and extended sections before running 'up version'.")
        return 0

    if action == "validate":
        if args.all or not (args.version_opt or args.version):
            changelogs = validate_changelog_dir(cfg.changelog_dir)
            if not changelogs:
                info(f"No changelog files in {cfg.changelog_dir}.")
                return 0
            for changelog in changelogs:
                info(f"valid: {changelog.version} — {changelog.title} ({changelog.path})")
            return 0
        version = str(parse_version(args.version_opt or args.version))
        changelog = parse_changelog_file(cfg.changelog_path_for(version), expected_version=version)
        info(f"valid: {changelog.version} — {changelog.title}")
        return 0

    if action == "extract":
        version = str(parse_version(args.version_opt or args.version or read_version(root, cfg)[0]))
        changelog = parse_changelog_file(cfg.changelog_path_for(version), expected_version=version)
        if args.format == "release":
            text = release_body(changelog, cfg.require("changelog_url"))
        elif args.format == "web":
            text = changelog.full_web
        else:
            text = json.dumps(changelog_to_dict(changelog, cfg.get("changelog_url")),
                              ensure_ascii=False, indent=2) + "\n"
        if args.output:
            Path(args.output).write_text(text, encoding="utf-8")
        else:
            sys.stdout.write(text)
        return 0

    if action == "title":
        version = str(parse_version(args.version_opt or args.version or read_version(root, cfg)[0]))
        changelog = parse_changelog_file(cfg.changelog_path_for(version), expected_version=version)
        tag = f"{cfg.tag_prefix}{version}"
        if args.json:
            info(json.dumps({"version": version, "title": changelog.title, "heading": changelog.heading}))
        else:
            info(cfg.fmt_release_title(tag, version, changelog.title))
        return 0

    if action == "list":
        for changelog in validate_changelog_dir(cfg.changelog_dir):
            info(f"{changelog.version}\t{changelog.title}")
        return 0

    raise UpError(f"unknown changelog action: {action}")
