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
"""Small shared CLI helpers."""

from __future__ import annotations

import os
import sys
from pathlib import Path
from typing import Any

from .errors import UpError


def eprint(*args: Any) -> None:
    print(*args, file=sys.stderr)


def info(message: str = "") -> None:
    print(message)


def prompt_confirm(prompt: str, yes: bool) -> bool:
    """Ask a yes/no question unless --yes was passed.

    Non-interactive sessions must pass --yes; otherwise the command fails
    instead of assuming consent.
    """
    if yes:
        return True
    if not sys.stdin.isatty():
        raise UpError("confirmation required: re-run interactively or pass --yes")
    answer = input(f"{prompt} [y/N] ").strip().lower()
    if answer not in ("y", "yes"):
        raise UpError("aborted by user")
    return True


def require_destructive_confirmation(summary: str, yes: bool, confirmed_flag: bool,
                                     expected: str) -> None:
    """Destructive flags (--unpublish/--delete-tag) need explicit confirmation."""
    if yes and not confirmed_flag:
        # --yes is not enough on its own for irreversible remote deletions.
        if not sys.stdin.isatty():
            raise UpError(
                "destructive flags require --confirm-destructive "
                "(or an interactive confirmation); --yes alone is not sufficient"
            )
    if confirmed_flag:
        return
    if not sys.stdin.isatty():
        raise UpError(
            "destructive flags require explicit confirmation: pass --confirm-destructive "
            f"(type {expected!r} interactively to confirm)"
        )
    print(summary)
    typed = input(f"Type '{expected}' to confirm: ").strip()
    if typed != expected:
        raise UpError("confirmation did not match; aborted")


def resolve_cli_root(explicit: str | None) -> Path:
    """Resolve the repository root from --root, git, or cwd."""
    from .git import find_repo_root

    if explicit:
        return Path(explicit).resolve()
    env_root = os.environ.get("UP_ROOT")
    if env_root:
        return Path(env_root).resolve()
    cwd = Path.cwd().resolve()
    if (cwd / ".up.json").is_file():
        return cwd
    try:
        return find_repo_root(cwd)
    except Exception:
        return cwd


def json_ready(value: Any) -> Any:
    if isinstance(value, Path):
        return str(value)
    if isinstance(value, dict):
        return {str(k): json_ready(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [json_ready(v) for v in value]
    return value
