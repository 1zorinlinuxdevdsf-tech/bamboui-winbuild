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
"""up deploy [version]: re-run/redeploy an existing release tag."""

from __future__ import annotations

import os
from typing import Any

from ..config import load_config
from ..errors import UpError
from ..git import resolve_default_branch, run_git, tag_exists
from ..operations import read_version, repository_client
from ..util import info, resolve_cli_root
from ..versioning import parse_version, version_to_tag


def register(sub: Any) -> None:
    parser = sub.add_parser(
        "deploy",
        help="re-run the release workflow for an existing tag (rebuild artifacts and redeploy docs)",
    )
    parser.add_argument("version", nargs="?", help="existing release version (defaults to VERSION)")
    parser.add_argument("--dry-run", action="store_true", help="print what would be dispatched")
    parser.add_argument("--no-watch", action="store_true", help="dispatch without waiting for completion")
    parser.add_argument("--watch-timeout", type=int,
                        default=int(os.environ.get("UP_WATCH_TIMEOUT", "1800")))
    parser.set_defaults(func=run)


def run(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    if args.version:
        version = str(parse_version(args.version))
    else:
        version, _ = read_version(root, cfg)
    tag = version_to_tag(version, cfg.tag_prefix)
    workflow = str(cfg.require("release_workflow"))

    if args.dry_run:
        info("Deploy plan (dry run)")
        info(f"  tag: {tag}")
        info(f"  workflow: {workflow} (workflow_dispatch)")
        info("  docs sync window: enabled before publish, disabled after docs deploy")
        if not args.no_watch:
            info("  watch: yes")
        return 0

    # Verify the tag exists locally or on origin before dispatching.
    exists = tag_exists(root, tag)
    if not exists:
        proc = run_git(root, "ls-remote", "--tags", "origin", f"refs/tags/{tag}", check=False, timeout=20)
        exists = proc.returncode == 0 and bool(proc.stdout.strip())
    if not exists:
        raise UpError(f"tag {tag} does not exist locally or on origin; cannot redeploy")

    client, repository = repository_client(root, cfg)
    client.require_token()
    branch = resolve_default_branch(root, str(cfg.get("default_branch", "auto")),
                                    allow_network=True, client=client)
    before = {int(r.get("id", 0)) for r in client.list_workflow_runs(workflow, per_page=30)}
    client.dispatch_workflow(workflow, branch, {"tag": tag})
    info(f"Dispatched {workflow} on {repository}@{branch} for {tag}")
    if args.no_watch:
        info("Not waiting for the run (--no-watch).")
        return 0
    run = client.find_dispatched_run(workflow, before)
    run_id = int(run.get("id", 0))
    info(f"Workflow run: {client.run_url(run)}")
    completed = client.wait_for_run(run_id, timeout=args.watch_timeout)
    if completed.get("conclusion") != "success":
        raise UpError(
            f"release workflow run {run_id} finished with conclusion: {completed.get('conclusion')}"
        )
    info(f"Redeploy succeeded: {client.run_url(completed)}")
    return 0
