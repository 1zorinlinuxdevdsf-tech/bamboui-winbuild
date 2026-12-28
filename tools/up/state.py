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
"""Docs sync state file (docs-sync.state) parsing and formatting.

The state file is committed on the default branch and is the real, fork-friendly
switch evaluated by the docs workflow. Missing or malformed state fails closed
(disabled), so unreleased main changes never reach the public docs by accident.
"""

from __future__ import annotations

import datetime as dt
import json
from dataclasses import dataclass
from pathlib import Path

from .errors import StateError


@dataclass(frozen=True)
class DocsState:
    enabled: bool
    updated_at: str | None = None
    reason: str = ""

    def to_dict(self) -> dict[str, object]:
        return {
            "enabled": self.enabled,
            "updated_at": self.updated_at,
            "reason": self.reason,
        }


def now_iso() -> str:
    return dt.datetime.now(dt.timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def make_state(enabled: bool, reason: str, updated_at: str | None = None) -> DocsState:
    return DocsState(enabled=bool(enabled), updated_at=updated_at or now_iso(), reason=reason)


def format_state(state: DocsState) -> str:
    return json.dumps(state.to_dict(), ensure_ascii=False, indent=2) + "\n"


def parse_state_text(text: str, source: str = "<state>") -> DocsState:
    try:
        data = json.loads(text)
    except json.JSONDecodeError as exc:
        raise StateError(f"{source}: invalid JSON: {exc}") from exc
    if not isinstance(data, dict):
        raise StateError(f"{source}: docs sync state must be a JSON object")
    if "enabled" not in data or not isinstance(data["enabled"], bool):
        raise StateError(f"{source}: 'enabled' must be a boolean")
    updated_at = data.get("updated_at")
    if updated_at is not None and not isinstance(updated_at, str):
        raise StateError(f"{source}: 'updated_at' must be a string")
    reason = data.get("reason", "")
    if not isinstance(reason, str):
        raise StateError(f"{source}: 'reason' must be a string")
    return DocsState(enabled=data["enabled"], updated_at=updated_at, reason=reason)


def missing_state() -> DocsState:
    return DocsState(enabled=False, updated_at=None, reason="missing docs sync state (fail-closed)")


def read_state_file(path: str | Path, *, strict: bool = True) -> DocsState:
    file_path = Path(path)
    if not file_path.is_file():
        return missing_state()
    try:
        text = file_path.read_text(encoding="utf-8")
    except OSError as exc:
        if strict:
            raise StateError(f"cannot read {file_path}: {exc}") from exc
        return DocsState(False, None, f"unreadable docs sync state (fail-closed): {exc}")
    try:
        return parse_state_text(text, str(file_path))
    except StateError:
        if strict:
            raise
        return DocsState(False, None, f"malformed docs sync state (fail-closed): {file_path}")


def state_gate(path: str | Path) -> DocsState:
    """Fail-closed read used by workflow gates."""
    return read_state_file(path, strict=False)
