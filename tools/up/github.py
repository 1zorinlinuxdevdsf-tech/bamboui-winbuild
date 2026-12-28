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
"""Minimal GitHub REST client (stdlib urllib) plus token discovery.

No owner, repository, token or URL is hardcoded: the repository comes from
.up.json, GITHUB_REPOSITORY or the git remote; the API base comes from
GITHUB_API_URL (default https://api.github.com); tokens come from UP_GITHUB_TOKEN,
GITHUB_TOKEN, GH_TOKEN or an authenticated `gh` CLI.
"""

from __future__ import annotations

import base64
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from typing import Any, Iterable

from .errors import GitHubError, StateError, UpError
from .state import DocsState, format_state, make_state, missing_state, parse_state_text

ACTIVE_RUN_STATUSES = {
    "queued", "in_progress", "waiting", "requested", "pending", "in_queue",
}


def get_token(explicit: str | None = None) -> str | None:
    if explicit:
        return explicit
    for env_name in ("UP_GITHUB_TOKEN", "GITHUB_TOKEN", "GH_TOKEN"):
        value = os.environ.get(env_name)
        if value and value.strip():
            return value.strip()
    try:
        proc = subprocess.run(
            ["gh", "auth", "token"],
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            timeout=5,
        )
        if proc.returncode == 0 and proc.stdout.strip():
            return proc.stdout.strip()
    except (FileNotFoundError, subprocess.TimeoutExpired, OSError):
        pass
    return None


def api_base() -> str:
    return (os.environ.get("GITHUB_API_URL") or "https://api.github.com").rstrip("/")


@dataclass
class RemoteFile:
    text: str
    sha: str
    data: dict[str, Any]


@dataclass
class StateWriteResult:
    changed: bool
    state: DocsState
    commit_sha: str | None = None
    commit_url: str | None = None


class GitHubClient:
    def __init__(self, repository: str, token: str | None = None,
                 api_url: str | None = None, timeout: int = 30) -> None:
        self.repository = repository
        self.token = token if token is not None else get_token()
        self.api_url = (api_url or api_base()).rstrip("/")
        self.timeout = timeout
        self._default_branch: str | None = None

    def require_token(self) -> str:
        if not self.token:
            raise GitHubError(
                "GitHub authentication required: set UP_GITHUB_TOKEN, GITHUB_TOKEN or GH_TOKEN, "
                "or authenticate with 'gh auth login'"
            )
        return self.token

    def _url(self, path: str) -> str:
        if path.startswith("http://") or path.startswith("https://"):
            return path
        return f"{self.api_url}{path}"

    def request(self, method: str, path: str, body: Any = None,
                allowed_statuses: Iterable[int] = (), parse_json: bool = True,
                timeout: int | None = None) -> Any:
        url = self._url(path)
        data = None
        headers = {
            "Accept": "application/vnd.github+json",
            "X-GitHub-Api-Version": "2022-11-28",
            "User-Agent": "bambooui-up",
        }
        if self.token:
            headers["Authorization"] = f"Bearer {self.token}"
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        request = urllib.request.Request(url, data=data, headers=headers, method=method)
        try:
            with urllib.request.urlopen(request, timeout=timeout or self.timeout) as response:
                status = response.status
                raw = response.read()
        except urllib.error.HTTPError as exc:
            status = exc.code
            raw = exc.read()
            if status in allowed_statuses:
                return None
            message = ""
            try:
                parsed = json.loads(raw.decode("utf-8", errors="replace"))
                if isinstance(parsed, dict):
                    message = str(parsed.get("message") or "")
                    errors = parsed.get("errors")
                    if errors:
                        message += f" ({errors})"
            except Exception:
                message = raw.decode("utf-8", errors="replace")[:300]
            raise GitHubError(
                f"GitHub API {method} {path} failed with HTTP {status}"
                + (f": {message}" if message else ""),
                status=status,
            ) from exc
        except urllib.error.URLError as exc:
            raise GitHubError(f"GitHub API request failed: {exc.reason}") from exc
        if not parse_json or not raw:
            return raw
        try:
            return json.loads(raw.decode("utf-8"))
        except json.JSONDecodeError as exc:
            raise GitHubError(f"GitHub API returned invalid JSON for {method} {path}") from exc

    # ── Repository metadata ────────────────────────────────────────────────
    def get_default_branch(self) -> str:
        if self._default_branch:
            return self._default_branch
        data = self.request("GET", f"/repos/{self.repository}")
        branch = data.get("default_branch") if isinstance(data, dict) else None
        if not branch:
            raise GitHubError(f"cannot determine default branch for {self.repository}")
        self._default_branch = str(branch)
        return self._default_branch

    # ── Contents API ───────────────────────────────────────────────────────
    def get_file(self, path: str, ref: str | None = None) -> RemoteFile | None:
        quoted = urllib.parse.quote(path, safe="/")
        query = f"?ref={urllib.parse.quote(ref, safe='')}" if ref else ""
        data = self.request("GET", f"/repos/{self.repository}/contents/{quoted}{query}",
                            allowed_statuses=(404,))
        if data is None:
            return None
        if not isinstance(data, dict) or data.get("type") != "file":
            raise GitHubError(f"GitHub contents path is not a file: {path}")
        content = data.get("content", "")
        try:
            raw = base64.b64decode(content) if content else b""
            text = raw.decode("utf-8")
        except Exception as exc:
            raise GitHubError(f"cannot decode GitHub contents for {path}: {exc}") from exc
        return RemoteFile(text=text, sha=str(data.get("sha", "")), data=data)

    def put_file(self, path: str, branch: str, content: str, message: str) -> dict[str, Any]:
        self.require_token()
        existing = self.get_file(path, ref=branch)
        body: dict[str, Any] = {
            "message": message,
            "content": base64.b64encode(content.encode("utf-8")).decode("ascii"),
            "branch": branch,
        }
        if existing and existing.sha:
            body["sha"] = existing.sha
        quoted = urllib.parse.quote(path, safe="/")
        data = self.request("PUT", f"/repos/{self.repository}/contents/{quoted}", body=body)
        return data if isinstance(data, dict) else {}

    # ── Docs sync state ────────────────────────────────────────────────────
    def read_state(self, branch: str, state_file: str) -> DocsState:
        remote = self.get_file(state_file, ref=branch)
        if remote is None:
            return missing_state()
        try:
            return parse_state_text(remote.text, f"{self.repository}@{branch}:{state_file}")
        except StateError as exc:
            return DocsState(False, None, f"malformed docs sync state on {branch} (fail-closed): {exc}")

    def write_state(self, branch: str, state_file: str, enabled: bool,
                    reason: str) -> StateWriteResult:
        self.require_token()
        current = self.read_state(branch, state_file)
        if current.enabled == bool(enabled):
            return StateWriteResult(changed=False, state=current)
        new_state = make_state(bool(enabled), reason)
        verb = "enable" if enabled else "disable"
        message = f"chore(docs): {verb} automatic docs sync"
        response = self.put_file(state_file, branch, format_state(new_state), message)
        commit = response.get("commit") if isinstance(response, dict) else None
        commit_sha = commit.get("sha") if isinstance(commit, dict) else None
        commit_url = commit.get("html_url") if isinstance(commit, dict) else None
        verified = self.read_state(branch, state_file)
        if verified.enabled != bool(enabled):
            raise GitHubError(
                f"docs sync state verification failed after writing {state_file} on {branch}"
            )
        return StateWriteResult(changed=True, state=verified,
                                commit_sha=commit_sha, commit_url=commit_url)

    # ── Actions workflow runs ──────────────────────────────────────────────
    def list_workflow_runs(self, workflow: str, *, per_page: int = 30,
                           event: str | None = None) -> list[dict[str, Any]]:
        params: dict[str, str] = {"per_page": str(per_page)}
        if event:
            params["event"] = event
        workflow_q = urllib.parse.quote(workflow, safe="")
        query = urllib.parse.urlencode(params)
        data = self.request(
            "GET",
            f"/repos/{self.repository}/actions/workflows/{workflow_q}/runs?{query}",
        )
        runs = data.get("workflow_runs", []) if isinstance(data, dict) else []
        return [r for r in runs if isinstance(r, dict)]

    def active_runs(self, workflow: str) -> list[dict[str, Any]]:
        runs = self.list_workflow_runs(workflow, per_page=50)
        return [r for r in runs if str(r.get("status", "")) in ACTIVE_RUN_STATUSES]

    def cancel_run(self, run_id: int) -> None:
        self.require_token()
        self.request(
            "POST",
            f"/repos/{self.repository}/actions/runs/{run_id}/cancel",
            allowed_statuses=(409,),
        )

    def get_run(self, run_id: int) -> dict[str, Any]:
        data = self.request("GET", f"/repos/{self.repository}/actions/runs/{run_id}")
        return data if isinstance(data, dict) else {}

    def dispatch_workflow(self, workflow: str, ref: str, inputs: dict[str, str] | None = None) -> None:
        self.require_token()
        body: dict[str, Any] = {"ref": ref}
        if inputs:
            body["inputs"] = {str(k): str(v) for k, v in inputs.items()}
        workflow_q = urllib.parse.quote(workflow, safe="")
        self.request(
            "POST",
            f"/repos/{self.repository}/actions/workflows/{workflow_q}/dispatches",
            body=body,
        )

    def find_dispatched_run(self, workflow: str, before_ids: set[int], *,
                            timeout: int = 90, poll_interval: float = 2.0) -> dict[str, Any]:
        deadline = time.monotonic() + timeout
        while True:
            runs = self.list_workflow_runs(workflow, per_page=30, event="workflow_dispatch")
            candidates = [
                r for r in runs
                if int(r.get("id", 0)) not in before_ids
                and str(r.get("event", "")) == "workflow_dispatch"
            ]
            if candidates:
                return max(candidates, key=lambda r: int(r.get("id", 0)))
            if time.monotonic() >= deadline:
                raise GitHubError(
                    f"dispatched run for workflow {workflow} did not appear within {timeout}s"
                )
            time.sleep(poll_interval)

    def wait_for_run(self, run_id: int, *, timeout: int = 1800,
                     poll_interval: float = 5.0, quiet: bool = False) -> dict[str, Any]:
        deadline = time.monotonic() + timeout
        last_status: str | None = None
        run: dict[str, Any] = {}
        while True:
            run = self.get_run(run_id)
            status = str(run.get("status", ""))
            conclusion = run.get("conclusion")
            if status != last_status and not quiet:
                label = status + (f" ({conclusion})" if conclusion else "")
                print(f"run {run_id}: {label}")
                last_status = status
            if status == "completed":
                break
            if time.monotonic() >= deadline:
                raise GitHubError(f"run {run_id} did not complete within {timeout}s", status=None)
            time.sleep(poll_interval)
        return run

    # ── Releases ───────────────────────────────────────────────────────────
    def list_releases(self, per_page: int = 100) -> list[dict[str, Any]]:
        data = self.request("GET", f"/repos/{self.repository}/releases?per_page={per_page}")
        return [r for r in data if isinstance(r, dict)] if isinstance(data, list) else []

    def get_release_by_tag(self, tag: str) -> dict[str, Any] | None:
        tag_q = urllib.parse.quote(tag, safe="")
        data = self.request("GET", f"/repos/{self.repository}/releases/tags/{tag_q}",
                            allowed_statuses=(404,))
        return data if isinstance(data, dict) else None

    def delete_release(self, release_id: int) -> None:
        self.require_token()
        self.request("DELETE", f"/repos/{self.repository}/releases/{release_id}",
                     allowed_statuses=(404,))

    def update_release(self, release_id: int, updates: dict[str, Any]) -> dict[str, Any]:
        self.require_token()
        data = self.request("PATCH", f"/repos/{self.repository}/releases/{release_id}",
                            body=updates)
        return data if isinstance(data, dict) else {}

    def run_url(self, run: dict[str, Any]) -> str:
        url = run.get("html_url")
        if url:
            return str(url)
        run_id = run.get("id")
        return f"https://github.com/{self.repository}/actions/runs/{run_id}" if run_id else ""


def wait_for_workflow_run(client: GitHubClient, workflow: str, *, ref: str,
                          inputs: dict[str, str] | None = None,
                          timeout: int = 1800) -> dict[str, Any]:
    """Dispatch a workflow, locate the new run and wait for completion."""
    before = {int(r.get("id", 0)) for r in client.list_workflow_runs(workflow, per_page=30)}
    client.dispatch_workflow(workflow, ref, inputs)
    run = client.find_dispatched_run(workflow, before)
    run_id = int(run.get("id", 0))
    if not run_id:
        raise GitHubError(f"dispatched workflow {workflow} returned no run id")
    completed = client.wait_for_run(run_id, timeout=timeout)
    return completed
