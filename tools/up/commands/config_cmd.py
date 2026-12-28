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
"""up config: inspect .up.json values (used by workflows to avoid hardcoding)."""

from __future__ import annotations

import json
from typing import Any

from ..config import load_config
from ..errors import ConfigError
from ..util import info, json_ready, resolve_cli_root


def register(sub: Any) -> None:
    parser = sub.add_parser("config", help="inspect .up.json configuration")
    actions = parser.add_subparsers(dest="config_action", required=True)
    get = actions.add_parser("get", help="print a single dotted key as plain text")
    get.add_argument("key")
    get.add_argument("--json", action="store_true", help="JSON-encode the value")
    show = actions.add_parser("show", help="print the merged configuration as JSON")
    show.set_defaults(func=run_show)
    get.set_defaults(func=run_get)
    parser.set_defaults(func=run_show)


def run_get(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    value = cfg.get(args.key, None)
    if value is None:
        raise ConfigError(f"key not found in .up.json: {args.key}")
    if isinstance(value, (dict, list)) or args.json:
        print(json.dumps(json_ready(value), ensure_ascii=False))
    elif isinstance(value, bool):
        print("true" if value else "false")
    else:
        print(value)
    return 0


def run_show(args: Any) -> int:
    root = resolve_cli_root(getattr(args, "root", None))
    cfg = load_config(root)
    print(json.dumps(json_ready(cfg.data), ensure_ascii=False, indent=2))
    return 0
