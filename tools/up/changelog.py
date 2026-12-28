#!/usr/bin/env python3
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
"""Changelog protocol parser, validator, extractor and standalone CLI.

Shared by the `up` command pack and GitHub Actions. Changelog files live at
`docs/changelog/changelog-<version>.md` (no frontmatter):

    # 0.0.1 — Release title

    ## Summary of changes
    - ...

    ## Bugs fixed / PRs accepted
    - ...

    <!-- extended -->
    ## Extended version

    ### Area
    - ...

Everything before `<!-- extended -->` is the short GitHub Release body.
Everything from the marker onward is shown on the website full changelog page
but omitted from the GitHub Release body.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
    __package__ = "up"

from .config import load_config
from .errors import ChangelogError, ConfigError, UpError
from .versioning import parse_version, version_sort_key
from .util import resolve_cli_root

MARKER = "<!-- extended -->"
_HEADING_RE = re.compile(r"^# ([0-9]+\.[0-9]+\.[0-9]+) — (.+?)\s*$")
_CHANGELOG_NAME_RE = re.compile(r"^changelog-([0-9]+\.[0-9]+\.[0-9]+)\.md$")
_SUMMARY_HEADING = "## Summary of changes"
_BUGS_HEADING = "## Bugs fixed / PRs accepted"
_EXTENDED_HEADING = "## Extended version"
_BULLET_RE = re.compile(r"^-\s+\S")
_AREA_RE = re.compile(r"^###\s+\S")

_LICENSE_COMMENT = """<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->"""


@dataclass(frozen=True)
class Changelog:
    version: str
    title: str
    heading: str
    short_body: str
    extended_body: str
    full_web: str
    source: str | None = None
    path: Path | None = None


def _normalize(text: str) -> str:
    if text.startswith("\ufeff"):
        text = text[1:]
    return text.replace("\r\n", "\n").replace("\r", "\n")


def parse_changelog_text(text: str, expected_version: str | None = None,
                         source: str | None = None,
                         path: Path | None = None) -> Changelog:
    """Parse and strictly validate a changelog document."""
    where = source or (str(path) if path else "<changelog>")
    normalized = _normalize(text)
    lines = normalized.split("\n")

    non_empty = [(idx, line) for idx, line in enumerate(lines) if line.strip()]
    if not non_empty:
        raise ChangelogError(f"{where}: changelog is empty")

    first_idx, first_line = non_empty[0]
    if first_line.strip() == "---":
        raise ChangelogError(f"{where}: YAML frontmatter is not allowed in changelog files")
    for idx in range(first_idx):
        if lines[idx].strip():
            raise ChangelogError(f"{where}: content before the title heading is not allowed")
    heading_match = _HEADING_RE.match(first_line.strip())
    if not heading_match:
        raise ChangelogError(
            f"{where}: first line must be '# <version> — <Release title>' "
            f"(with an em dash U+2014), got {first_line.strip()!r}"
        )
    version, title = heading_match.group(1), heading_match.group(2).strip()
    try:
        parse_version(version)
    except Exception as exc:
        raise ChangelogError(f"{where}: invalid version in heading: {exc}") from exc
    if expected_version is not None and version != str(expected_version):
        raise ChangelogError(
            f"{where}: heading version {version} does not match expected version {expected_version}"
        )
    heading = first_line.strip()

    marker_indices = [i for i, line in enumerate(lines) if line.strip() == MARKER]
    if not marker_indices:
        raise ChangelogError(f"{where}: missing '{MARKER}' marker")
    if len(marker_indices) > 1:
        raise ChangelogError(f"{where}: '{MARKER}' marker must appear exactly once")
    marker_idx = marker_indices[0]
    if marker_idx <= first_idx:
        raise ChangelogError(f"{where}: marker must come after the short release sections")

    short_lines = lines[first_idx + 1:marker_idx]
    extended_lines = lines[marker_idx + 1:]

    # No extra H1 headings anywhere.
    for idx, line in enumerate(lines):
        if idx == first_idx:
            continue
        if line.startswith("# "):
            raise ChangelogError(f"{where}: unexpected extra title heading: {line.strip()!r}")

    # Validate the short release body.
    current_section: str | None = None
    seen_summary = False
    seen_bugs = False
    bullets_in_summary = 0
    bullets_in_bugs = 0
    for line in short_lines:
        stripped = line.strip()
        if stripped.startswith("## "):
            if stripped == _SUMMARY_HEADING:
                if seen_summary:
                    raise ChangelogError(f"{where}: duplicate '{_SUMMARY_HEADING}' section")
                if seen_bugs:
                    raise ChangelogError(f"{where}: '{_SUMMARY_HEADING}' must come before '{_BUGS_HEADING}'")
                seen_summary = True
                current_section = "summary"
            elif stripped == _BUGS_HEADING:
                if seen_bugs:
                    raise ChangelogError(f"{where}: duplicate '{_BUGS_HEADING}' section")
                if not seen_summary:
                    raise ChangelogError(f"{where}: '{_BUGS_HEADING}' must come after '{_SUMMARY_HEADING}'")
                seen_bugs = True
                current_section = "bugs"
            else:
                raise ChangelogError(
                    f"{where}: unexpected section heading in short body: {stripped!r} "
                    f"(expected only '{_SUMMARY_HEADING}' and '{_BUGS_HEADING}' before the marker)"
                )
        elif stripped == _EXTENDED_HEADING:
            raise ChangelogError(f"{where}: '{_EXTENDED_HEADING}' must come after '{MARKER}'")
        elif stripped.startswith("### "):
            raise ChangelogError(f"{where}: sub-headings are only allowed in the extended section")
        elif _BULLET_RE.match(line):
            if current_section == "summary":
                bullets_in_summary += 1
            elif current_section == "bugs":
                bullets_in_bugs += 1

    if not seen_summary:
        raise ChangelogError(f"{where}: missing '{_SUMMARY_HEADING}' section")
    if not seen_bugs:
        raise ChangelogError(f"{where}: missing '{_BUGS_HEADING}' section")
    if bullets_in_summary == 0:
        raise ChangelogError(f"{where}: '{_SUMMARY_HEADING}' needs at least one '- ...' bullet")
    if bullets_in_bugs == 0:
        raise ChangelogError(f"{where}: '{_BUGS_HEADING}' needs at least one '- ...' bullet (use '- None.')")

    # Validate the extended section.
    ext_nonempty = [(i, line) for i, line in enumerate(extended_lines) if line.strip()]
    if not ext_nonempty:
        raise ChangelogError(f"{where}: missing extended section after '{MARKER}'")
    first_ext = ext_nonempty[0][1].strip()
    if first_ext != _EXTENDED_HEADING:
        raise ChangelogError(
            f"{where}: content after '{MARKER}' must start with '{_EXTENDED_HEADING}', got {first_ext!r}"
        )
    area_names: list[str] = []
    area_bullets: dict[str, int] = {}
    current_area: str | None = None
    for line in extended_lines[ext_nonempty[0][0] + 1:]:
        stripped = line.strip()
        if stripped.startswith("## "):
            raise ChangelogError(
                f"{where}: unexpected '{stripped}'; only '{_EXTENDED_HEADING}' and '### Area' headings are allowed after the marker"
            )
        if stripped.startswith("### "):
            if not _AREA_RE.match(stripped):
                raise ChangelogError(f"{where}: area heading needs a name: {stripped!r}")
            area = stripped[4:].strip()
            if area in area_bullets:
                raise ChangelogError(f"{where}: duplicate extended area '{area}'")
            area_names.append(area)
            area_bullets[area] = 0
            current_area = area
        elif _BULLET_RE.match(line) and current_area is not None:
            area_bullets[current_area] += 1
    if not area_names:
        raise ChangelogError(
            f"{where}: extended section needs at least one '### Area' subsection"
        )
    for area in area_names:
        if area_bullets[area] == 0:
            raise ChangelogError(
                f"{where}: extended area '{area}' needs at least one '- ...' bullet"
            )

    short_body = "\n".join(short_lines).strip()
    extended_body = "\n".join(extended_lines).strip()
    web_lines = [line for idx, line in enumerate(lines) if idx != marker_idx]
    full_web = "\n".join(web_lines).strip() + "\n"

    return Changelog(
        version=version,
        title=title,
        heading=heading,
        short_body=short_body,
        extended_body=extended_body,
        full_web=full_web,
        source=where,
        path=path,
    )


def parse_changelog_file(path: str | os.PathLike[str], expected_version: str | None = None) -> Changelog:
    file_path = Path(path)
    if not file_path.is_file():
        raise ChangelogError(f"missing changelog file: {file_path}")
    try:
        text = file_path.read_text(encoding="utf-8")
    except OSError as exc:
        raise ChangelogError(f"cannot read changelog {file_path}: {exc}") from exc
    filename_version = None
    match = _CHANGELOG_NAME_RE.match(file_path.name)
    if match:
        filename_version = match.group(1)
        if expected_version is None:
            expected_version = filename_version
    parsed = parse_changelog_text(text, expected_version=expected_version, path=file_path)
    if filename_version is not None and filename_version != parsed.version:
        raise ChangelogError(
            f"{file_path}: filename version {filename_version} does not match heading version {parsed.version}"
        )
    return parsed


def changelog_files(changelog_dir: str | os.PathLike[str]) -> list[Path]:
    directory = Path(changelog_dir)
    if not directory.is_dir():
        return []
    files = [
        p for p in directory.iterdir()
        if p.is_file() and _CHANGELOG_NAME_RE.match(p.name)
    ]
    return sorted(files, key=lambda p: version_sort_key(_CHANGELOG_NAME_RE.match(p.name).group(1)), reverse=True)


def validate_changelog_dir(changelog_dir: str | os.PathLike[str]) -> list[Changelog]:
    parsed: list[Changelog] = []
    seen: set[str] = set()
    for file_path in changelog_files(changelog_dir):
        changelog = parse_changelog_file(file_path)
        if changelog.version in seen:
            raise ChangelogError(f"{file_path}: duplicate changelog version {changelog.version}")
        seen.add(changelog.version)
        parsed.append(changelog)
    return parsed


def release_body(changelog: Changelog, url_template: str) -> str:
    if "{version}" not in url_template:
        raise ConfigError("changelog URL template must contain {version}")
    url = url_template.replace("{version}", changelog.version)
    body = changelog.short_body.rstrip()
    return f"{body}\n\n[Read the extended changelog]({url})\n"


def release_title(changelog: Changelog, template: str, tag: str) -> str:
    return (template
            .replace("{tag}", tag)
            .replace("{version}", changelog.version)
            .replace("{title}", changelog.title))


def scaffold_changelog(version: str, title: str, *, license_comment: bool = True) -> str:
    parsed = parse_version(version)
    clean_title = title.strip() or "Release title"
    base = f"""# {parsed} — {clean_title}

## Summary of changes
- Describe the main user-visible changes.

## Bugs fixed / PRs accepted
- List fixed bugs and accepted PRs (use `- None.` when there are none).

{MARKER}
## Extended version

### Area
- Detailed implementation notes, migration notes and internals.
"""
    if license_comment:
        base += f"\n{_LICENSE_COMMENT}\n"
    # Validate the scaffold so changes to the template cannot drift from the parser.
    parse_changelog_text(base, expected_version=str(parsed), source="<scaffold>")
    return base


def changelog_to_dict(changelog: Changelog, url_template: str | None = None) -> dict[str, str]:
    data = {
        "version": changelog.version,
        "title": changelog.title,
        "heading": changelog.heading,
        "short_body": changelog.short_body,
        "extended_body": changelog.extended_body,
        "full_web": changelog.full_web,
    }
    if url_template:
        data["release_body"] = release_body(changelog, url_template)
    return data


def _resolve_root(explicit: str | None) -> Path:
    return resolve_cli_root(explicit)


def _load_config_optional(root: Path):
    try:
        return load_config(root)
    except ConfigError:
        return None


def _cmd_validate(args: argparse.Namespace) -> int:
    root = _resolve_root(args.root)
    config = _load_config_optional(root)
    targets: list[Path] = []
    if args.paths:
        targets.extend(Path(p) for p in args.paths)
    if args.version:
        if config is None:
            raise UpError("--version needs a repository with .up.json")
        targets.append(config.changelog_path_for(args.version))
    if args.all or not targets:
        if config is None:
            raise UpError("--all needs a repository with .up.json")
        changelogs = validate_changelog_dir(config.changelog_dir)
        if not changelogs:
            print(f"no changelog files in {config.changelog_dir}")
            return 0
        for changelog in changelogs:
            print(f"valid: {changelog.version} — {changelog.title}")
        return 0
    for target in targets:
        changelog = parse_changelog_file(target, expected_version=args.version or None)
        print(f"valid: {changelog.version} — {changelog.title}")
    return 0


def extract_changelog(config, version: str, url_template: str | None = None) -> Changelog:
    changelog = parse_changelog_file(config.changelog_path_for(version), expected_version=version)
    return changelog


def _cmd_extract(args: argparse.Namespace) -> int:
    root = _resolve_root(args.root)
    config = _load_config_optional(root)
    if config is None:
        raise UpError("extract needs a repository with .up.json")
    changelog = parse_changelog_file(config.changelog_path_for(args.version),
                                     expected_version=args.version)
    url_template = args.url_template or config.get("changelog_url")
    if not url_template:
        raise ConfigError("no changelog_url configured and no --url-template provided")
    if args.format == "release":
        output = release_body(changelog, url_template)
    elif args.format == "web":
        output = changelog.full_web
    elif args.format == "json":
        output = json.dumps(changelog_to_dict(changelog, url_template), ensure_ascii=False, indent=2) + "\n"
    else:
        raise UpError(f"unknown format: {args.format}")
    if args.output:
        Path(args.output).write_text(output, encoding="utf-8")
    else:
        sys.stdout.write(output)
    return 0


def _cmd_title(args: argparse.Namespace) -> int:
    root = _resolve_root(args.root)
    config = _load_config_optional(root)
    if config is None:
        raise UpError("title needs a repository with .up.json")
    changelog = parse_changelog_file(config.changelog_path_for(args.version),
                                     expected_version=args.version)
    if args.release:
        tag = args.tag or f"{config.tag_prefix}{changelog.version}"
        print(release_title(changelog, config.require("release_title_template"), tag))
    else:
        print(changelog.heading.lstrip("# ").strip())
    return 0


def _cmd_list(args: argparse.Namespace) -> int:
    root = _resolve_root(args.root)
    config = _load_config_optional(root)
    if config is None:
        raise UpError("list needs a repository with .up.json")
    changelogs = validate_changelog_dir(config.changelog_dir)
    for changelog in changelogs:
        print(f"{changelog.version}\t{changelog.title}")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="changelog.py",
        description="Validate and extract BamboUI changelog files (shared with GitHub Actions).",
    )
    parser.add_argument("--root", help="repository root (defaults to the current git repository)")
    sub = parser.add_subparsers(dest="subcommand", required=True)

    validate = sub.add_parser("validate", help="validate changelog files")
    validate.add_argument("--all", action="store_true", help="validate every changelog in docs/changelog")
    validate.add_argument("--version", help="validate docs/changelog/changelog-<version>.md")
    validate.add_argument("paths", nargs="*", help="explicit changelog files")
    validate.set_defaults(func=_cmd_validate)

    extract = sub.add_parser("extract", help="extract release body, web body or JSON")
    extract.add_argument("--version", required=True)
    extract.add_argument("--format", choices=["release", "web", "json"], default="release")
    extract.add_argument("--output", help="write to a file instead of stdout")
    extract.add_argument("--url-template", help="override changelog_url template")
    extract.set_defaults(func=_cmd_extract)

    title = sub.add_parser("title", help="print the changelog title")
    title.add_argument("--version", required=True)
    title.add_argument("--tag", help="tag for --release title formatting")
    title.add_argument("--release", action="store_true", help="use release_title_template")
    title.set_defaults(func=_cmd_title)

    listing = sub.add_parser("list", help="list valid changelogs newest first")
    listing.set_defaults(func=_cmd_list)
    return parser


def main(argv: Iterable[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(list(argv) if argv is not None else None)
    try:
        return int(args.func(args) or 0)
    except UpError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
