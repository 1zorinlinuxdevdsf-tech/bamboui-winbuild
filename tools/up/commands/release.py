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
"""up release info: validate a release tag against VERSION and its changelog.

Used by GitHub Actions so version/tag/changelog consistency and release-note
extraction stay in shared Python code rather than YAML.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from ..changelog import parse_changelog_file, release_title, release_body
from ..config import load_config
from ..errors import UpError
from ..operations import read_version
from ..util import info, json_ready, resolve_cli_root
from ..versioning import parse_version, tag_to_version, version_to_tag


def register(sub: Any) -> None:
    parser = sub.add_parser("release", help="release helpers for CI")
    actions = parser.add_subparsers(dest="release_action", required=True)
    release_info = actions.add_parser("info", help="validate tag/VERSION/changelog and print release metadata")
    release_info.add_argument("--tag", required=True)
    release_info.add_argument("--json", action="store_true")
    release_info.add_argument("--github-output", action="store_true",
                              help="print key=value lines suitable for appending to $GITHUB_OUTPUT")
    release_info.set_defaults(func=run_info)


def run_info(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    tag = args.tag.strip()
    version = tag_to_version(tag, cfg.tag_prefix)
    expected_tag = version_to_tag(version, cfg.tag_prefix)
    if tag != expected_tag:
        raise UpError(f"tag {tag!r} is not canonical (expected {expected_tag!r})")
    current, parsed = read_version(root, cfg)
    if current != version:
        raise UpError(f"tag {tag} implies version {version}, but VERSION contains {current}")
    changelog = parse_changelog_file(cfg.changelog_path_for(version), expected_version=version)
    title = release_title(changelog, cfg.require("release_title_template"), tag)
    url = cfg.fmt_changelog_url(version)
    body = release_body(changelog, cfg.require("changelog_url"))
    data = {
        "version": version,
        "tag": tag,
        "title": title,
        "changelog_path": cfg.changelog_relative(version),
        "changelog_url": url,
    }
    if args.github_output:
        for key, value in data.items():
            clean = str(value).replace("\n", " ").replace("\r", " ")
            print(f"{key}={clean}")
        return 0
    if args.json:
        out = dict(data)
        out["release_body"] = body
        print(json.dumps(json_ready(out), ensure_ascii=False, indent=2))
        return 0
    info(f"version={version} tag={tag}")
    info(f"title={title}")
    info(f"changelog={data['changelog_path']} url={url}")
    return 0
