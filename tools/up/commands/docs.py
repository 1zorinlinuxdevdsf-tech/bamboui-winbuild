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
"""up docs enable|disable|status|state|deploy: Cloudflare Pages docs sync control.

Canonical state lives in docs-sync.state on the default branch (JSON, fail-closed).
`enable`/`disable` update it through the GitHub Contents API (works from any
fork, no hardcoded repo); `deploy` dispatches the docs workflow pinned to a git
ref or builds/deploys locally with wrangler. When disabled, docs workflow runs
are skipped and in-flight docs deploys are cancelled.
"""

from __future__ import annotations

import json
import os
import shlex
import shutil
import subprocess
import tempfile
from pathlib import Path
from typing import Any

from ..config import load_config
from ..errors import GitHubError, UpError
from ..git import detect_repository, resolve_default_branch
from ..github import GitHubClient, get_token
from ..state import read_state_file, state_gate
from ..util import eprint, info, json_ready, resolve_cli_root


def register(sub: Any) -> None:
    parser = sub.add_parser("docs", help="docs sync toggle (Cloudflare Pages) and deploy helpers")
    actions = parser.add_subparsers(dest="docs_action", required=True)

    enable = actions.add_parser("enable", help="enable automatic docs deployment from the default branch / releases")
    enable.add_argument("--reason", default="manual enable")
    enable.add_argument("--dry-run", action="store_true")
    enable.add_argument("--branch", help="override the target branch")
    enable.set_defaults(func=run_enable)

    disable = actions.add_parser("disable", help="disable automatic docs deployment and cancel active docs runs")
    disable.add_argument("--reason", default="manual disable")
    disable.add_argument("--dry-run", action="store_true")
    disable.add_argument("--branch", help="override the target branch")
    disable.add_argument("--no-cancel-runs", action="store_true")
    disable.add_argument("--best-effort", action="store_true",
                         help="exit 0 with a warning if the state cannot be updated (for finally steps)")
    disable.set_defaults(func=run_disable)

    status = actions.add_parser("status", help="show local and remote docs sync state")
    status.add_argument("--json", action="store_true")
    status.add_argument("--offline", action="store_true")
    status.set_defaults(func=run_status)

    state = actions.add_parser("state", help="read local docs-sync.state (workflow gate)")
    state.add_argument("--offline", action="store_true", help="accepted for symmetry; local read only")
    state.add_argument("--json", action="store_true")
    state.add_argument("--github-output", action="store_true")
    state.set_defaults(func=run_state)

    deploy = actions.add_parser("deploy", help="build and deploy the website pinned to a docs ref, or dispatch the docs workflow")
    deploy.add_argument("target_ref", nargs="?", help="docs git ref (branch/tag/SHA); defaults to the default branch")
    deploy.add_argument("--ref", dest="ref_opt", help="docs git ref (alternative to positional)")
    deploy.add_argument("--workflow", action="store_true", help="dispatch the docs workflow instead of building locally")
    deploy.add_argument("--release-tag", default="", help="optional release tag passed to the docs workflow")
    deploy.add_argument("--no-watch", action="store_true")
    deploy.add_argument("--timeout", type=int, default=int(os.environ.get("UP_WATCH_TIMEOUT", "1800")))
    deploy.add_argument("--dry-run", action="store_true")
    deploy.add_argument("--force", action="store_true", help="bypass the docs sync disabled check")
    deploy.add_argument("--site-dir", help="local website source directory (overrides docs.website_dir)")
    deploy.set_defaults(func=run_deploy)

    parser.set_defaults(func=lambda args: parser.print_help() or 1)


def _config_root(args: Any):
    root = resolve_cli_root(getattr(args, "root", None))
    return root, load_config(root)


def _client_and_repo(root: Path, cfg: Any) -> tuple[GitHubClient, str]:
    repository = detect_repository(root, str(cfg.get("github.repository", "auto")))
    return GitHubClient(repository), repository


def _resolve_branch(root: Path, cfg: Any, client: GitHubClient | None,
                    explicit: str | None, *, dry_run: bool) -> str:
    if explicit:
        return explicit
    configured = str(cfg.get("default_branch", "auto"))
    if configured.strip().lower() != "auto":
        return configured
    if not dry_run and client is not None:
        try:
            return client.get_default_branch()
        except Exception:
            pass
    return resolve_default_branch(root, "auto", allow_network=False)


def _set_state(args: Any, enabled: bool) -> int:
    root, cfg = _config_root(args)
    state_file = str(cfg.require("docs.state_file"))
    docs_workflow = str(cfg.get("docs.workflow", "") or "")
    try:
        client, repository = _client_and_repo(root, cfg)
        if args.dry_run:
            branch = _resolve_branch(root, cfg, None, getattr(args, "branch", None), dry_run=True)
            local = read_state_file(cfg.state_file, strict=False)
            info("Docs sync plan (dry run)")
            info(f"  repository: {repository}")
            info(f"  branch: {branch}")
            info(f"  state file: {state_file}")
            info(f"  enabled: {str(local.enabled).lower()} -> {str(enabled).lower()} ({args.reason})")
            if not enabled and not getattr(args, "no_cancel_runs", False) and docs_workflow:
                info(f"  cancel active runs of {docs_workflow}")
            return 0
        client.require_token()
        branch = _resolve_branch(root, cfg, client, getattr(args, "branch", None), dry_run=False)
        result = client.write_state(branch, state_file, enabled, args.reason)
        state_word = "enabled" if enabled else "disabled"
        if result.changed:
            suffix = f" (commit {result.commit_sha})" if result.commit_sha else ""
            info(f"Docs sync {state_word} on {repository}@{branch}: {state_file}{suffix}")
        else:
            info(f"Docs sync already {state_word} on {repository}@{branch}.")
        if not enabled and not getattr(args, "no_cancel_runs", False) and docs_workflow:
            try:
                active = client.active_runs(docs_workflow)
                if not active:
                    info(f"No active {docs_workflow} runs to cancel.")
                for run in active:
                    rid = int(run.get("id", 0))
                    if not rid:
                        continue
                    try:
                        client.cancel_run(rid)
                        info(f"Cancelled docs run {rid}: {client.run_url(run)}")
                    except Exception as exc:
                        eprint(f"warning: could not cancel docs run {rid}: {exc}")
            except Exception as exc:
                eprint(f"warning: could not list active docs runs: {exc}")
        return 0
    except UpError as exc:
        if enabled or not getattr(args, "best_effort", False):
            raise
        eprint(f"warning: could not disable docs sync: {exc}")
        return 0


def run_enable(args: Any) -> int:
    return _set_state(args, True)


def run_disable(args: Any) -> int:
    return _set_state(args, False)


def run_status(args: Any) -> int:
    root, cfg = _config_root(args)
    state_file = str(cfg.require("docs.state_file"))
    local = read_state_file(cfg.state_file, strict=False)
    data: dict[str, Any] = {
        "repository": None,
        "state_file": state_file,
        "local": local.to_dict(),
        "remote": None,
        "remote_error": None,
    }
    try:
        client, repository = _client_and_repo(root, cfg)
        data["repository"] = repository
        if not args.offline:
            try:
                branch = _resolve_branch(root, cfg, client, None, dry_run=False)
                remote = client.read_state(branch, state_file)
                data["remote"] = remote.to_dict()
                data["remote_branch"] = branch
            except Exception as exc:
                data["remote_error"] = str(exc)
    except Exception as exc:
        data["remote_error"] = data["remote_error"] or str(exc)
    if args.json:
        print(json.dumps(json_ready(data), ensure_ascii=False, indent=2))
        return 0
    info(f"Repository: {data['repository'] or 'unresolved'}")
    info(f"Local {state_file}: {'enabled' if local.enabled else 'disabled'}"
         + (f" ({local.reason})" if local.reason else ""))
    if data["remote"] is not None:
        remote = data["remote"]
        info(f"Remote {data.get('remote_branch')}: {'enabled' if remote['enabled'] else 'disabled'}"
             + (f" ({remote.get('reason')})" if remote.get("reason") else ""))
    elif args.offline:
        info("Remote: skipped (--offline)")
    elif data["remote_error"]:
        info(f"Remote: unavailable ({data['remote_error']})")
    return 0


def run_state(args: Any) -> int:
    _root, cfg = _config_root(args)
    state_file = str(cfg.require("docs.state_file"))
    state = state_gate(cfg.state_file)
    if args.github_output:
        print(f"enabled={'true' if state.enabled else 'false'}")
        print(f"reason={state.reason or ''}".replace("\n", " "))
        print(f"state_file={state_file}")
        return 0
    if args.json:
        print(json.dumps(json_ready(state.to_dict()), ensure_ascii=False))
        return 0
    info(f"docs sync: {'enabled' if state.enabled else 'disabled'}"
         + (f" ({state.reason})" if state.reason else ""))
    return 0


def _normalize_ref(ref: str) -> str:
    value = ref.strip()
    for prefix in ("refs/heads/", "refs/tags/"):
        if value.startswith(prefix):
            value = value[len(prefix):]
    return value


def _ensure_site_dir(root: Path, cfg: Any, args: Any) -> tuple[Path, Path | None]:
    if args.site_dir:
        path = Path(args.site_dir).resolve()
        if not path.is_dir():
            raise UpError(f"website directory not found: {path}")
        return path, None
    configured = str(cfg.get("docs.website_dir", "") or "").strip()
    if configured:
        candidate = (root / configured).resolve()
        if candidate.is_dir():
            return candidate, None
    website_repo = str(cfg.get("docs.website_repository", "") or "").strip()
    if not website_repo:
        raise UpError("website source not found: set docs.website_dir to a local checkout or docs.website_repository")
    if args.dry_run:
        return (root / configured if configured else root / "website"), None
    tmp = Path(tempfile.mkdtemp(prefix="bambooui-web-"))
    try:
        proc = subprocess.run(
            ["git", "clone", "--depth", "1", f"https://github.com/{website_repo}.git", str(tmp)],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            timeout=300,
        )
        if proc.returncode != 0:
            raise UpError(
                f"could not clone website repository {website_repo}: {proc.stderr.strip() or proc.stdout.strip()}"
            )
    except Exception:
        shutil.rmtree(tmp, ignore_errors=True)
        raise
    return tmp, tmp


def run_deploy(args: Any) -> int:
    root, cfg = _config_root(args)
    client, repository = _client_and_repo(root, cfg)
    docs_workflow = str(cfg.get("docs.workflow", "") or "")
    state_file = str(cfg.require("docs.state_file"))
    branch = _resolve_branch(root, cfg, client, None, dry_run=args.dry_run)
    raw_ref = args.ref_opt or args.target_ref or branch
    ref = _normalize_ref(raw_ref)

    if args.dry_run:
        info("Docs deploy plan (dry run)")
        info(f"  repository: {repository}")
        info(f"  docs ref: {ref}")
        info(f"  mode: {'workflow dispatch' if args.workflow else 'local build + wrangler deploy'}")
        if not args.workflow:
            site_dir, _ = _ensure_site_dir(root, cfg, args)
            info(f"  site dir: {site_dir}")
            info(f"  build: {cfg.require('docs.build_command')}")
            info(f"  deploy: {cfg.require('docs.deploy_command')} {cfg.get('docs.output_dir')} --project-name {cfg.get('docs.pages_project')} --branch {branch}")
        return 0

    # State check: docs sync must be enabled unless --force.
    if not args.force:
        state = None
        state_error: str | None = None
        if client.token:
            try:
                branch = client.get_default_branch()
                state = client.read_state(branch, state_file)
            except Exception as exc:
                state_error = str(exc)
        if state is None:
            state = read_state_file(cfg.state_file, strict=False)
        if not state.enabled:
            raise UpError(
                "docs sync is disabled"
                + (f" ({state.reason})" if state.reason else "")
                + (f" [remote check: {state_error}]" if state_error else "")
                + "; run './up docs enable' or pass --force"
            )

    if args.workflow:
        if not docs_workflow:
            raise UpError("docs.workflow is not configured (the website is deployed locally via 'up docs deploy')")
        client.require_token()
        before = {int(r.get("id", 0)) for r in client.list_workflow_runs(docs_workflow, per_page=30)}
        inputs = {"docs_ref": ref}
        if args.release_tag:
            inputs["release_tag"] = args.release_tag
        client.dispatch_workflow(docs_workflow, branch, inputs)
        info(f"Dispatched {docs_workflow} on {repository}@{branch} for docs ref {ref}")
        if args.no_watch:
            info("Not waiting for the run (--no-watch).")
            return 0
        run = client.find_dispatched_run(docs_workflow, before)
        run_id = int(run.get("id", 0))
        info(f"Docs workflow run: {client.run_url(run)}")
        completed = client.wait_for_run(run_id, timeout=args.timeout)
        if completed.get("conclusion") != "success":
            raise UpError(
                f"docs workflow run {run_id} finished with conclusion: {completed.get('conclusion')}"
            )
        info(f"Docs workflow succeeded: {client.run_url(completed)}")
        return 0

    # Local build + Cloudflare Pages direct upload via wrangler.
    token = get_token()
    env = os.environ.copy()
    env["DOCS_REPO"] = repository
    env["DOCS_REF"] = ref
    if token:
        env.setdefault("GITHUB_TOKEN", token)
    for var in ("CLOUDFLARE_API_TOKEN", "CLOUDFLARE_ACCOUNT_ID"):
        if not env.get(var):
            raise UpError(
                f"missing {var}: export it (or configure the documented GitHub Actions secret) "
                "to deploy Cloudflare Pages from the CLI"
            )
    site_dir, cleanup = _ensure_site_dir(root, cfg, args)
    try:
        build_cmd = shlex.split(str(cfg.require("docs.build_command")))
        info(f"Building website in {site_dir} (DOCS_REPO={repository}, DOCS_REF={ref})...")
        env_build = env.copy()
        # Sanitize any local override so the build fetches from GitHub as required.
        env_build.pop("DOCS_LOCAL_ROOT", None)
        proc = subprocess.run(build_cmd, cwd=str(site_dir), env=env_build)
        if proc.returncode != 0:
            raise UpError(f"website build failed with exit code {proc.returncode}")
        output_dir = str(cfg.require("docs.output_dir"))
        if not (site_dir / output_dir).is_dir():
            raise UpError(f"website build output directory not found: {site_dir / output_dir}")
        pages_project = str(cfg.require("docs.pages_project"))
        deploy_cmd = shlex.split(str(cfg.require("docs.deploy_command")))
        deploy_cmd += [output_dir, "--project-name", pages_project, "--branch", branch]
        info(f"Deploying {output_dir} to Cloudflare Pages project {pages_project}...")
        proc = subprocess.run(deploy_cmd, cwd=str(site_dir), env=env)
        if proc.returncode != 0:
            raise UpError(f"Cloudflare Pages deploy failed with exit code {proc.returncode}")
        info(f"Docs deployed: {cfg.get('docs.site_url') or pages_project}")
        return 0
    finally:
        if cleanup is not None:
            shutil.rmtree(cleanup, ignore_errors=True)
