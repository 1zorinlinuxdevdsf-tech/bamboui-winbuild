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
"""Repository configuration (.up.json) loading with fork-overridable defaults."""

from __future__ import annotations

import copy
import json
import os
from pathlib import Path
from typing import Any

from .errors import ConfigError

CONFIG_FILENAME = ".up.json"

DEFAULTS: dict[str, Any] = {
    "version_file": "VERSION",
    "version_files": [],
    "tag_prefix": "v",
    "default_branch": "auto",
    "release_workflow": "release.yml",
    "release_title_template": "{tag} — {title}",
    "changelog_dir": "docs/changelog",
    "changelog_url": "",
    "github": {
        "repository": "auto",
    },
    "docs": {
        "workflow": "docs.yml",
        "state_file": "docs-sync.state",
        "pages_project": "",
        "site_url": "",
        "website_repository": "",
        "website_dir": "",
        "package_manager": "npm",
        "build_command": "npm run build",
        "output_dir": "dist",
        "deploy_command": "npx --yes wrangler@4 pages deploy",
    },
}


def _merge(base: dict[str, Any], override: dict[str, Any]) -> dict[str, Any]:
    out = copy.deepcopy(base)
    for key, value in override.items():
        if isinstance(value, dict) and isinstance(out.get(key), dict):
            out[key] = _merge(out[key], value)
        else:
            out[key] = value
    return out


class Config:
    """Parsed .up.json with dotted lookups."""

    def __init__(self, data: dict[str, Any], root: Path, path: Path) -> None:
        self.data = data
        self.root = Path(root)
        self.path = Path(path)
        self._validate()

    def _validate(self) -> None:
        if not isinstance(self.data, dict):
            raise ConfigError(f"{self.path}: configuration must be a JSON object")
        for key in ("version_file", "tag_prefix", "default_branch", "release_workflow",
                    "release_title_template", "changelog_dir"):
            value = self.data.get(key)
            if not isinstance(value, str) or not value.strip():
                raise ConfigError(f"{self.path}: '{key}' must be a non-empty string")
        if "{title}" not in self.data["release_title_template"] and "{tag}" not in self.data["release_title_template"]:
            raise ConfigError(f"{self.path}: release_title_template must contain {{tag}} or {{title}}")
        if not isinstance(self.data.get("changelog_url"), str) or "{version}" not in self.data["changelog_url"]:
            raise ConfigError(f"{self.path}: changelog_url must be a string containing {{version}}")
        version_files = self.data.get("version_files", [])
        if not isinstance(version_files, list):
            raise ConfigError(f"{self.path}: version_files must be a list")
        for index, entry in enumerate(version_files):
            if not isinstance(entry, dict):
                raise ConfigError(f"{self.path}: version_files[{index}] must be an object")
            path = entry.get("path")
            pattern = entry.get("pattern")
            if not isinstance(path, str) or not path.strip():
                raise ConfigError(f"{self.path}: version_files[{index}].path must be a non-empty string")
            if not isinstance(pattern, str) or "{version}" not in pattern:
                raise ConfigError(
                    f"{self.path}: version_files[{index}].pattern must be a string containing {{version}}"
                )
        github = self.data.get("github")
        if not isinstance(github, dict) or not isinstance(github.get("repository", "auto"), str):
            raise ConfigError(f"{self.path}: github.repository must be a string (use 'auto' for auto-detection)")
        docs = self.data.get("docs")
        if not isinstance(docs, dict):
            raise ConfigError(f"{self.path}: docs must be an object")
        for key in ("state_file", "build_command", "output_dir", "deploy_command"):
            if not isinstance(docs.get(key), str) or not docs[key].strip():
                raise ConfigError(f"{self.path}: docs.{key} must be a non-empty string")
        # docs.workflow is optional: the website source/deploy is local (or via MCP), not a
        # GitHub Actions workflow, so an empty value disables workflow dispatch/cancel.
        if "workflow" in docs and not isinstance(docs.get("workflow"), str):
            raise ConfigError(f"{self.path}: docs.workflow must be a string")
        for key in ("pages_project", "site_url", "website_repository", "website_dir", "package_manager"):
            if not isinstance(docs.get(key, ""), str):
                raise ConfigError(f"{self.path}: docs.{key} must be a string")

    def get(self, dotted: str, default: Any = None) -> Any:
        value: Any = self.data
        for part in dotted.split("."):
            if not isinstance(value, dict) or part not in value:
                return default
            value = value[part]
        return value

    def require(self, dotted: str) -> Any:
        value = self.get(dotted, None)
        if value is None or (isinstance(value, str) and not value.strip()):
            raise ConfigError(f"{self.path}: '{dotted}' is not configured")
        return value

    def path_for(self, dotted_or_path: str, *, is_config_path: bool = True) -> Path:
        raw = self.get(dotted_or_path) if is_config_path else dotted_or_path
        if not isinstance(raw, str) or not raw.strip():
            raise ConfigError(f"{self.path}: '{dotted_or_path}' is not configured")
        return (self.root / raw).resolve()

    @property
    def version_file(self) -> Path:
        return self.path_for("version_file")

    @property
    def changelog_dir(self) -> Path:
        return self.path_for("changelog_dir")

    @property
    def state_file(self) -> Path:
        raw = self.require("docs.state_file")
        return (self.root / raw).resolve()

    @property
    def tag_prefix(self) -> str:
        return str(self.data["tag_prefix"])

    @property
    def version_files(self) -> list[dict[str, str]]:
        return list(self.data.get("version_files", []))

    def changelog_path_for(self, version: str) -> Path:
        return self.changelog_dir / f"changelog-{version}.md"

    def changelog_relative(self, version: str) -> str:
        rel = self.changelog_path_for(version).resolve().relative_to(self.root.resolve())
        return rel.as_posix()

    def fmt_changelog_url(self, version: str) -> str:
        template = self.require("changelog_url")
        return str(template).replace("{version}", version)

    def fmt_release_title(self, tag: str, version: str, title: str) -> str:
        template = self.require("release_title_template")
        return (str(template)
                .replace("{tag}", tag)
                .replace("{version}", version)
                .replace("{title}", title))


def load_config(root: str | os.PathLike[str]) -> Config:
    """Load .up.json from a repository root."""
    root_path = Path(root).resolve()
    config_path = root_path / CONFIG_FILENAME
    if not config_path.is_file():
        raise ConfigError(
            f"missing {CONFIG_FILENAME} in {root_path}; this repository does not configure the 'up' command pack"
        )
    try:
        raw = json.loads(config_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise ConfigError(f"{config_path}: invalid JSON: {exc}") from exc
    except OSError as exc:
        raise ConfigError(f"cannot read {config_path}: {exc}") from exc
    if not isinstance(raw, dict):
        raise ConfigError(f"{config_path}: configuration must be a JSON object")
    merged = _merge(DEFAULTS, raw)
    return Config(merged, root_path, config_path)
