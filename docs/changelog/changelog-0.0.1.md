# 0.0.1 — CI, release pipeline and docs sync

## Summary of changes
- Added an odometer versioning workflow (`VERSION` + `.up.json`), the `./up` command pack and a validated changelog protocol.
- Added GitHub Actions CI for Linux and native Windows, plus a tag-driven release workflow that publishes Linux and Windows SDK artifacts.
- Added automatic/manual Cloudflare Pages docs sync with a fail-closed toggle (`up docs enable|disable|status`) driven by repository files.

## Bugs fixed / PRs accepted
- None yet (initial release-tooling changelog prepared for the first tagged release; `VERSION` is still `0.0.0` until `./up version` runs).

<!-- extended -->
## Extended version

### Versioning and release tooling
- `VERSION` at the repository root is the source of truth; it starts at `0.0.0` and is synchronized with the CMake project version through a configurable pattern in `.up.json`.
- MINOR and PATCH roll over in base 10 while MAJOR is uncapped: `0.0.9 -> 0.1.0`, `0.9.9 -> 1.0.0`, `9.9.9 -> 10.0.0`.
- `./up` (Python 3 stdlib only, modular command discovery under `tools/up/commands/`, Windows wrapper `up.cmd`) provides `version`, `deploy`, `cancel`, `revert`, `status`, `doctor`, `changelog`, `docs` and `config`.
- `up version` validates the next changelog, updates all configured version files, commits, creates an annotated tag and pushes atomically; `--dry-run`, `--yes`, `--no-push`, `--no-watch`, `--allow-dirty` and `--message` are supported.
- `up deploy` re-dispatches the release workflow for an existing tag; `up cancel` cancels active runs, deletes a matching draft release and ensures docs sync is disabled without touching published tags or commits; `up revert` restores the previous release tree as a new rollback release and marks the bad release yanked/reverted.
- Unit tests cover odometer rollover, changelog parsing/extraction, config parsing, fork repository detection, dry-run/version flow in temporary git repositories, docs sync state and revert guards.

### GitHub Actions and artifacts
- `.github/workflows/ci.yml`: Linux (Ubuntu 24.04) configure/build/`ctest` with Dawn cache and software-Vulkan test setup; Windows (`windows-latest`) native MSVC build using vcpkg dependencies and the Dawn download cache; `up` unit tests and changelog validation.
- `.github/workflows/release.yml`: triggered by `v*.*.*` tags and `workflow_dispatch` with a tag input; jobs verify (Linux tests + changelog validation), build/package Linux SDK zip, build/package Windows SDK zip, and publish the GitHub Release with auto-generated notes disabled.
- Release assets: `bambooui-linux-x64-v<version>.zip` (`lib/libbamboo.so`, headers, `lib/pkgconfig/bamboo.pc`, `LICENSE`) and `bambooui-windows-x64-v<version>.zip` (`bin/bamboo.dll`, `lib/bamboo.lib`, headers, `lib/pkgconfig/bamboo.pc`, `LICENSE`).
- Release workflow extracts the short release body plus `[Read the extended changelog](...)` link with the shared `tools/up/changelog.py` CLI, failing if the changelog is missing or malformed.
- Windows install rules now install `RUNTIME` (DLL in `bin/`), `ARCHIVE` (import library in `lib/`) and headers/pkg-config. Windows CI excludes the Linux-toolchain `hot_reload` test and the XDG/AppImage-oriented `app_metadata_tool` test; GPU tests skip gracefully when no device is available.

### Docs sync and website
- `.github/workflows/docs.yml` builds the Astro website with docs and changelogs fetched from the GitHub repository at a pinned ref (`DOCS_REPO`, `DOCS_REF`) and deploys via Cloudflare Pages direct upload (Wrangler) when docs sync is enabled.
- `docs-sync.state` on the default branch is the canonical fail-closed toggle; missing or malformed state means disabled. When disabled, pushes to the default branch do not deploy docs and active docs runs are cancelled.
- Around a release the workflow enables docs sync, publishes the release, deploys docs pinned to the release tag, and always disables docs sync afterwards (including failure/cancel cleanup); `up cancel` also forces disabled and removes matching draft releases.
- The website loader (`bambooui-web/src/lib/docs.ts`) fetches `docs/en` and `docs/changelog/changelog-*.md` at build time from GitHub (optional `GITHUB_TOKEN` for private repositories). Changelog pages live at `/docs/changelog-<version>`, newest first, show the full extended content and hide the `<!-- extended -->` marker.

### Limitations
- This changelog is prepared for the first release but no tag or GitHub Release has been created yet; `VERSION` remains `0.0.0` until the maintainer runs `./up version`.
- The website source lives locally in `bambooui-web/` and has no GitHub repository; it fetches `docs/en` and `docs/changelog` from this repository through the GitHub API at build time. Docs deployment is a local `up docs deploy` / Cloudflare MCP upload gated by `docs-sync.state` (no GitHub Actions docs workflow). See `docs/en/contributing/ci-and-releases.md`.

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
