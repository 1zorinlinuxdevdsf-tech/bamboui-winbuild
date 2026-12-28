<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->

# Changelogs

This directory is the single source of truth for BamboUI release notes. Both the
GitHub Release body and the website changelog pages are generated/fetched from
these files. The website does **not** keep copies of them.

## File naming

```text
docs/changelog/changelog-<version>.md
```

- `<version>` is the odometer version from `VERSION` (for example `0.0.1`,
  `0.1.0`, `10.0.0`). The version in the filename must match the heading.
- Files have **no YAML frontmatter**.
- `README.md` (this file) is documentation and is ignored by the validator and
  by the website changelog loader.

## Exact English format

```markdown
# 0.0.1 — <Release title>

## Summary of changes
- ...

## Bugs fixed / PRs accepted
- ...

<!-- extended -->
## Extended version

### Area
- ...long detailed changes...
```

Rules enforced by `tools/up/changelog.py`:

- The first line is `# <version> — <Release title>` using an em dash (`U+2014`).
- Before the marker there are exactly two sections, in order:
  `## Summary of changes` and `## Bugs fixed / PRs accepted`. Each needs at
  least one `- ...` bullet (write `- None.` when there is nothing to list).
- `<!-- extended -->` appears exactly once.
- After the marker, the content starts with `## Extended version` and has at
  least one `### <Area>` subsection; every area has at least one bullet.
- An optional trailing Apache-2.0 HTML comment is allowed (it is hidden when
  rendered and never appears in the short release body).

## What goes where

Everything **before** `<!-- extended -->` is the short release body. GitHub
Releases receive that short body plus a link to the full changelog:

```markdown
[Read the extended changelog](https://bamboui.art/docs/changelog-0.0.1)
```

Everything **from** `<!-- extended -->` onward (the `## Extended version`
heading and all `### Area` details) is omitted from the GitHub Release body and
shown in full on the website page
`https://bamboui.art/docs/changelog-<version>`. The marker itself is hidden.

## Commands

```bash
./up changelog --version 0.0.1 --title "First release"   # scaffold (default: next version)
./up changelog validate --all                            # validate every file
./up changelog validate --version 0.0.1                  # validate one file
./up changelog extract --version 0.0.1 --format release  # short body + extended link
./up changelog extract --version 0.0.1 --format web      # full page body (marker removed)
./up changelog list                                      # valid versions, newest first
python3 tools/up/changelog.py validate --all             # same code, standalone for CI
```

The URL template and directory come from `.up.json`
(`changelog_dir`, `changelog_url`), so forks can point the extended link at
their own site.

## Release protocol

`./up version` requires a valid `changelog-<next>.md`; it commits the
changelog with the version bump and creates the annotated tag. The release
workflow validates the tag version against `VERSION` and the changelog again,
fails if the file is missing/malformed/for a different version, and extracts the
release body with `tools/up/changelog.py` (no extraction logic lives in YAML).
