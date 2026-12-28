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
"""up cancel [run-id]: cancel active release/deploy runs, clean drafts, disable docs sync.

Never mutates published tags, commits or published releases.
"""

from __future__ import annotations

from typing import Any

from ..config import load_config
from ..errors import UpError
from ..git import resolve_default_branch, tag_exists
from ..operations import read_version, repository_client
from ..util import info, resolve_cli_root
from ..versioning import parse_version, version_to_tag


def register(sub: Any) -> None:
    parser = sub.add_parser(
        "cancel",
        help="cancel active release/deploy workflow runs, delete a matching draft release and disable docs sync",
    )
    parser.add_argument("run_id", nargs="?", type=int, help="specific workflow run id to cancel")
    parser.add_argument("--version", help="release version whose draft should be cleaned (defaults to VERSION)")
    parser.add_argument("--dry-run", action="store_true", help="print the plan without calling the API")
    parser.set_defaults(func=run)


def _cancel_runs(client: Any, workflow: str, label: str, run_id: int | None = None) -> list[int]:
    cancelled: list[int] = []
    if run_id is not None:
        client.cancel_run(run_id)
        info(f"Cancelled {label} run {run_id}")
        return [run_id]
    try:
        active = client.active_runs(workflow)
    except Exception as exc:
        raise UpError(f"could not list active runs for {workflow}: {exc}") from exc
    for run in active:
        rid = int(run.get("id", 0))
        if not rid:
            continue
        try:
            client.cancel_run(rid)
            cancelled.append(rid)
            info(f"Cancelled {label} run {rid}: {client.run_url(run)}")
        except Exception as exc:
            info(f"warning: could not cancel run {rid}: {exc}")
    if not cancelled:
        info(f"No active {label} runs to cancel.")
    return cancelled


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    if args.version:
        version = str(parse_version(args.version))
    else:
        version, _ = read_version(root, cfg)
    tag = version_to_tag(version, cfg.tag_prefix)
    release_workflow = str(cfg.require("release_workflow"))
    docs_workflow = str(cfg.get("docs.workflow", "") or "")
    state_file = str(cfg.require("docs.state_file"))
    client, repository = repository_client(root, cfg)

    if args.dry_run:
        info("Cancel plan (dry run)")
        info(f"  repository: {repository}")
        if args.run_id is not None:
            info(f"  cancel run: {args.run_id}")
        else:
            wf = f"{release_workflow} and {docs_workflow}" if docs_workflow else release_workflow
            info(f"  cancel active runs of {wf}")
        info(f"  delete draft release for tag: {tag} (published releases/tags are never touched)")
        info(f"  disable docs sync: {state_file} on default branch")
        return 0

    client.require_token()
    branch = resolve_default_branch(root, str(cfg.get("default_branch", "auto")),
                                    allow_network=True, client=client)

    # Cancel the requested run, or active release/docs deploy runs.
    if args.run_id is not None:
        run_data = client.get_run(args.run_id)
        _cancel_runs(client, release_workflow, "release", run_id=args.run_id)
        info(f"Run URL: {client.run_url(run_data)}")
    else:
        _cancel_runs(client, release_workflow, "release")
        if docs_workflow:
            _cancel_runs(client, docs_workflow, "docs")

    # Clean a matching draft release (never published releases or tags).
    try:
        releases = client.list_releases()
    except Exception as exc:
        raise UpError(f"could not list releases: {exc}") from exc
    drafts = [
        rel for rel in releases
        if rel.get("draft") and str(rel.get("tag_name", "")) == tag
    ]
    if drafts:
        for rel in drafts:
            release_id = int(rel.get("id", 0))
            client.delete_release(release_id)
            info(f"Deleted draft release for {tag} (id {release_id})")
    else:
        info(f"No draft release found for {tag}.")
    info(f"Published tags/commits/releases for {tag} were not modified.")

    # A cancelled release must not leave automatic docs sync enabled.
    try:
        result = client.write_state(branch, state_file, False,
                                    f"release {tag} cancelled")
        if result.changed:
            info(f"Disabled docs sync on {branch} ({result.commit_sha or 'updated'})")
        else:
            info(f"Docs sync is already disabled on {branch}.")
    except Exception as exc:
        raise UpError(
            f"runs cancelled, but could not ensure docs sync is disabled: {exc}; "
            "run 'up docs disable' to verify"
        ) from exc
    return 0
