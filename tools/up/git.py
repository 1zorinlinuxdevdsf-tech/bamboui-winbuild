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
"""Git helpers and repository/fork detection."""

from __future__ import annotations

import os
import re
import subprocess
from pathlib import Path
from typing import Iterable
from urllib.parse import urlsplit

from .errors import GitError

_REPO_RE = re.compile(r"^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")


def run_git(root: str | os.PathLike[str], *args: str, check: bool = True,
            timeout: int | None = None) -> subprocess.CompletedProcess[str]:
    cmd = ["git", *args]
    try:
        proc = subprocess.run(
            cmd,
            cwd=str(root),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=timeout,
        )
    except FileNotFoundError as exc:
        raise GitError("git is not installed or not on PATH") from exc
    except subprocess.TimeoutExpired as exc:
        raise GitError(f"git {' '.join(args)} timed out") from exc
    if check and proc.returncode != 0:
        detail = (proc.stderr or proc.stdout).strip()
        raise GitError(f"git {' '.join(args)} failed: {detail}")
    return proc


def find_repo_root(start: str | os.PathLike[str] | None = None) -> Path:
    cwd = Path(start).resolve() if start else Path.cwd()
    proc = run_git(cwd, "rev-parse", "--show-toplevel", check=False)
    if proc.returncode != 0 or not proc.stdout.strip():
        raise GitError(f"{cwd} is not inside a git repository")
    return Path(proc.stdout.strip()).resolve()


def is_git_repo(root: str | os.PathLike[str]) -> bool:
    proc = run_git(root, "rev-parse", "--is-inside-work-tree", check=False)
    return proc.returncode == 0 and proc.stdout.strip() == "true"


def status_entries(root: str | os.PathLike[str]) -> list[tuple[str, str]]:
    """Return [(status_code, path)] for tracked/untracked changes."""
    proc = run_git(root, "status", "--porcelain=v1", "-z", "-uall", check=False)
    if proc.returncode != 0:
        return []
    entries: list[tuple[str, str]] = []
    records = proc.stdout.split("\0")
    index = 0
    while index < len(records):
        record = records[index]
        index += 1
        if not record:
            continue
        code = record[:2]
        path = record[3:] if len(record) > 3 else record
        entries.append((code, path))
        if code and code[0] in ("R", "C"):
            # The source path follows as a separate NUL-terminated record.
            if index < len(records):
                index += 1
    return entries


def is_dirty(root: str | os.PathLike[str]) -> bool:
    return bool(status_entries(root))


def current_branch(root: str | os.PathLike[str]) -> str | None:
    proc = run_git(root, "symbolic-ref", "--quiet", "--short", "HEAD", check=False)
    branch = proc.stdout.strip()
    return branch or None


def commit_sha(root: str | os.PathLike[str], rev: str = "HEAD") -> str:
    proc = run_git(root, "rev-parse", rev)
    return proc.stdout.strip()


def tag_exists(root: str | os.PathLike[str], tag: str) -> bool:
    proc = run_git(root, "rev-parse", "--quiet", "--verify", f"refs/tags/{tag}", check=False)
    return proc.returncode == 0


def list_tags(root: str | os.PathLike[str]) -> list[str]:
    proc = run_git(root, "tag", "--list", check=False)
    if proc.returncode != 0:
        return []
    return [line.strip() for line in proc.stdout.splitlines() if line.strip()]


def remote_url(root: str | os.PathLike[str], remote: str = "origin") -> str | None:
    proc = run_git(root, "remote", "get-url", remote, check=False)
    if proc.returncode != 0:
        return None
    value = proc.stdout.strip()
    return value or None


def parse_remote_repository(url: str | None) -> str | None:
    """Extract owner/repo from an HTTPS, SSH or scp-like git remote URL."""
    if not url:
        return None
    raw = url.strip()
    if not raw:
        return None
    if "://" in raw:
        parsed = urlsplit(raw)
        path = parsed.path
    else:
        match = re.match(r"^(?:[^@/]+@)?[^:/]+:(.+)$", raw)
        if not match:
            return None
        path = match.group(1)
    path = path.strip("/")
    if path.endswith(".git"):
        path = path[:-4]
    parts = [part for part in path.split("/") if part]
    if len(parts) < 2:
        return None
    candidate = f"{parts[-2]}/{parts[-1]}"
    if not _REPO_RE.match(candidate):
        return None
    return candidate


def normalize_repository(value: str) -> str | None:
    raw = (value or "").strip()
    if raw.endswith(".git"):
        raw = raw[:-4]
    raw = raw.strip("/")
    return raw if _REPO_RE.match(raw) else None


def detect_repository(root: str | os.PathLike[str], configured: str = "auto",
                      env: dict[str, str] | None = None) -> str:
    """Resolve owner/repo without hardcoded values (config, env, git remote)."""
    env_map = os.environ if env is None else env
    if configured and configured.strip() and configured.strip().lower() != "auto":
        repo = normalize_repository(configured)
        if not repo:
            raise GitError(f"configured github.repository '{configured}' is not owner/name")
        return repo
    env_repo = normalize_repository(env_map.get("GITHUB_REPOSITORY", ""))
    if env_repo:
        return env_repo
    origin = remote_url(root, "origin")
    repo = parse_remote_repository(origin)
    if repo:
        return repo
    raise GitError(
        "cannot detect GitHub repository: set github.repository in .up.json, "
        "set GITHUB_REPOSITORY, or configure a GitHub origin remote"
    )


def resolve_default_branch(root: str | os.PathLike[str], explicit: str = "auto",
                           allow_network: bool = True, client=None) -> str:
    """Resolve the repository default branch (configured, symbolic ref, remote HEAD, current)."""
    if explicit and explicit.strip() and explicit.strip().lower() != "auto":
        return explicit.strip()
    proc = run_git(root, "symbolic-ref", "--quiet", "--short", "refs/remotes/origin/HEAD", check=False)
    if proc.returncode == 0 and proc.stdout.strip():
        value = proc.stdout.strip()
        if "/" in value:
            value = value.split("/", 1)[1]
        return value
    if allow_network:
        proc = run_git(root, "ls-remote", "--symref", "origin", "HEAD", check=False, timeout=15)
        if proc.returncode == 0:
            for line in proc.stdout.splitlines():
                match = re.match(r"^ref:\s+refs/heads/(\S+)\s+HEAD$", line.strip())
                if match:
                    return match.group(1)
        if client is not None:
            try:
                branch = client.get_default_branch()
                if branch:
                    return branch
            except Exception:
                pass
    branch = current_branch(root)
    return branch or "main"


def short_status(root: str | os.PathLike[str]) -> str:
    entries = status_entries(root)
    if not entries:
        return "clean"
    return f"{len(entries)} change(s)"


def allowed_dirty_paths(root: str | os.PathLike[str],
                        relative_paths: Iterable[str]) -> list[str]:
    """Return dirty paths that are not in the allowed set."""
    allowed = {p.replace("\\", "/").strip("/") for p in relative_paths}
    unexpected: list[str] = []
    for _code, path in status_entries(root):
        normalized = path.replace("\\", "/").strip('"')
        if normalized not in allowed:
            unexpected.append(normalized)
    return unexpected
