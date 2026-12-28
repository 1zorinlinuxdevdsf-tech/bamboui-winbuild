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
"""Error types for the `up` command pack."""

from __future__ import annotations


class UpError(Exception):
    """Base error that the CLI reports without a traceback."""


class ConfigError(UpError):
    """Invalid or missing .up.json configuration."""


class VersionError(UpError):
    """Invalid version or tag."""


class ChangelogError(UpError):
    """Missing or malformed changelog."""


class GitError(UpError):
    """Git preflight or command failure."""


class StateError(UpError):
    """Malformed docs sync state."""


class GitHubError(UpError):
    """GitHub API or authentication failure."""

    def __init__(self, message: str, status: int | None = None) -> None:
        super().__init__(message)
        self.status = status
