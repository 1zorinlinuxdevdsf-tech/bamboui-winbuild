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
"""Odometer versioning: MINOR and PATCH roll over in base 10, MAJOR is uncapped.

Valid versions are `MAJOR.MINOR.PATCH` where MAJOR is an arbitrary
non-negative decimal integer without leading zeros and MINOR/PATCH are a
single decimal digit (0-9). Advancing bumps PATCH; 0.0.9 -> 0.1.0,
0.9.9 -> 1.0.0 and 9.9.9 -> 10.0.0.
"""

from __future__ import annotations

import re
from dataclasses import dataclass

from .errors import VersionError

_SEMVER_RE = re.compile(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$")


@dataclass(frozen=True)
class Version:
    """A validated odometer version."""

    major: int
    minor: int
    patch: int

    def __str__(self) -> str:
        return f"{self.major}.{self.minor}.{self.patch}"

    def next(self) -> "Version":
        patch = self.patch + 1
        minor = self.minor
        major = self.major
        if patch > 9:
            patch = 0
            minor += 1
        if minor > 9:
            minor = 0
            major += 1
        return Version(major, minor, patch)

    def tag(self, prefix: str = "v") -> str:
        return f"{prefix}{self}"


def parse_version(text: str) -> Version:
    """Parse and validate a version string."""
    raw = (text or "").strip()
    match = _SEMVER_RE.match(raw)
    if not match:
        raise VersionError(
            f"invalid version '{raw}': expected MAJOR.MINOR.PATCH (for example 0.0.0 or 10.0.0)"
        )
    major, minor, patch = (int(group) for group in match.groups())
    if minor > 9 or patch > 9:
        raise VersionError(
            f"invalid version '{raw}': MINOR and PATCH are single base-10 odometer digits (0-9)"
        )
    return Version(major, minor, patch)


def next_version(version: str | Version) -> str:
    """Return the next odometer version as a string."""
    parsed = version if isinstance(version, Version) else parse_version(version)
    return str(parsed.next())


def bump(version: str | Version) -> Version:
    """Return the next odometer Version."""
    parsed = version if isinstance(version, Version) else parse_version(version)
    return parsed.next()


def version_to_tag(version: str | Version, prefix: str = "v") -> str:
    parsed = version if isinstance(version, Version) else parse_version(version)
    return f"{prefix}{parsed}"


def tag_to_version(tag: str, prefix: str = "v") -> str:
    raw = (tag or "").strip()
    if not raw.startswith(prefix):
        raise VersionError(f"tag '{raw}' does not start with configured prefix '{prefix}'")
    remainder = raw[len(prefix):]
    return str(parse_version(remainder))


def version_sort_key(version: str | Version) -> tuple[int, int, int]:
    parsed = version if isinstance(version, Version) else parse_version(version)
    return (parsed.major, parsed.minor, parsed.patch)


def newest_first(versions: list[str]) -> list[str]:
    return sorted(versions, key=version_sort_key, reverse=True)
