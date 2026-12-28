---
title: "CI, releases and docs sync"
group: dev
order: 20
summary: "GitHub Actions CI for Linux and Windows, odometer versioning, the changelog protocol, the up command pack, release artifacts and the Cloudflare Pages docs sync toggle."
---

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

# CI, releases and docs sync

Everything release-related is driven by repository files and one small Python
tool, `up`, plus three GitHub Actions workflows. No repository owner, token or
site URL is hardcoded in scripts or workflow YAML: values come from
`.up.json`, `GITHUB_REPOSITORY`, the git remote, `GITHUB_API_URL` and the
standard GitHub/Cloudflare environment variables.

## Versioning

- `VERSION` at the repository root is the source of truth. It starts at
  `0.0.0`.
- `.up.json` lists files synchronized with `VERSION`; the default configuration
  updates the CMake line `project(BamboUI VERSION {version} LANGUAGES C CXX)`.
- MINOR and PATCH roll over in base 10, MAJOR is uncapped:
  `0.0.0 -> 0.0.1 -> ... -> 0.0.9 -> 0.1.0 -> ... -> 0.9.9 -> 1.0.0 -> ... -> 9.9.9 -> 10.0.0`.
- Tags use the configured `tag_prefix` (`v` by default): `v0.0.1`,
  `v0.1.0`, `v10.0.0`.
- Forks override paths, tag prefix, changelog URL, workflow names, website
  repository/pages project and docs settings in their own `.up.json`.

## Changelog protocol

Changelogs live at `docs/changelog/changelog-<version>.md` with **no YAML
frontmatter**. The full protocol and validation rules are documented in
`docs/changelog/README.md`. In short:

```markdown
# 0.0.1 — <Release title>

## Summary of changes
- ...

## Bugs fixed / PRs accepted
- ...

<!-- extended -->
## Extended version

### Area
- ...
```

Everything before `<!-- extended -->` is the short GitHub Release body; the
release workflow appends
`[Read the extended changelog](<changelog_url with {version}>)`.
Everything from the marker onward is omitted from GitHub Release notes and shown
in full on the website at `/docs/changelog-<version>` (the marker itself is
hidden). The same Python module/CLI is used by `up` and by GitHub Actions:

```bash
python3 tools/up/changelog.py validate --all
python3 tools/up/changelog.py extract --version 0.0.1 --format release --output body.md
python3 tools/up/changelog.py extract --version 0.0.1 --format web
```

`./up version` refuses to run without a valid changelog for the target version,
and the release workflow fails if the file is missing, malformed, or for a
different version than `VERSION`/`tag`.

## The `up` command pack

`./up` (Python 3 stdlib only, command modules discovered under
`tools/up/commands/`) works from any fork; `up.cmd` wraps it on Windows. The
repository root is found from git; override with `./up --root <path> ...`.

| Command | Purpose |
| --- | --- |
| `up version [version]` | Validate the next changelog, update `VERSION` and configured files, commit, create an annotated tag, push atomically, optionally watch the release workflow. Flags: `--dry-run`, `--yes`, `--no-push`, `--no-watch`, `--allow-dirty`, `--message`. |
| `up deploy [version]` | Re-run/redeploy an existing release tag by dispatching `release.yml` (`workflow_dispatch` input `tag`). Flags: `--dry-run`, `--no-watch`. |
| `up cancel [run-id]` | Cancel the given or active release/docs runs via the GitHub API, delete a matching **draft** release, and force docs sync disabled. Published tags, commits and releases are never modified. |
| `up revert [version]` | Safe rollback: restore the tree of `--to <version>` (default: previous release tag) as a new odometer version with a rollback changelog, push atomically, and mark the bad GitHub release yanked/reverted. `--unpublish` deletes the bad GitHub release; `--delete-tag` deletes the tag locally and on origin. Both destructive flags require explicit confirmation (`--confirm-destructive` or typing the tag interactively). |
| `up status` | Show repository detection, branch/default branch, current/next version, next changelog validity, changelog count, working tree, local/remote docs sync state, latest release and active release runs. `--json`, `--offline`. |
| `up doctor` | Check Python/git, config, `VERSION` and configured version file synchronization, changelog directory/files, repository detection, docs state file, optional tools (`gh`, `npm`, `npx`, `wrangler`) and (unless `--offline`) the GitHub API. Fails with exit code 1 on hard failures. |
| `up changelog` | Scaffold the next changelog (`up changelog --version 0.0.1 --title "..."`), or use `validate`, `extract`, `list`, `title`. |
| `up docs enable\|disable\|status\|state\|deploy` | Toggle/inspect docs sync and deploy docs. See below. |
| `up config get <key>` / `show` | Read `.up.json` values (used by workflows so YAML has no hardcoded URLs/repositories/projects). |
| `up release info --tag <tag>` | Validate tag vs `VERSION` vs changelog and print release metadata; `--github-output` emits `key=value` lines for GitHub Actions. |

Authentication is resolved from `UP_GITHUB_TOKEN`, `GITHUB_TOKEN`,
`GH_TOKEN`, or an authenticated `gh` CLI. Repository detection uses
`github.repository` in `.up.json` (when not `auto`), then
`GITHUB_REPOSITORY`, then the `origin` remote URL. Unit tests run without
network:

```bash
python3 -m unittest discover -s tools/up/tests -v
```

## GitHub Actions

### CI (`.github/workflows/ci.yml`)

Triggers on pushes to `master`/`main`, pull requests and
`workflow_dispatch`, with minimal `contents: read` permissions and concurrency
cancellation per ref.

- **cli-tests** (Ubuntu): runs `python3 -m unittest discover -s tools/up/tests`
  and validates all changelog files.
- **linux** (Ubuntu 24.04): installs the documented CMake/GLFW/X11/FreeType/
  HarfBuzz/ICU/Vulkan/Xvfb dependencies, caches Dawn under `third_party/dawn`
  (keyed by `cmake/Dependencies.cmake`) and CMake FetchContent sources under
  `build/_deps`, configures with Ninja, builds, and runs
  `ctest --test-dir build --output-on-failure` under Xvfb with software Vulkan
  (lavapipe) available. GPU tests skip cleanly when no device is present.
- **windows** (`windows-latest`): installs vcpkg dependencies for
  `x64-windows-static-md` (ICU, GLFW3, FreeType, HarfBuzz with FreeType, WebP,
  TIFF) with a binary cache, caches Dawn under `third_party/dawn-win` (CMake
  auto-downloads the pinned Windows archive on a cache miss), builds
  `bamboo` (`bamboo.dll` + `bamboo.lib`) and the test executables through
  `build-windows.ps1`, runs `ctest` from the same MSVC environment excluding
  the Linux-oriented `hot_reload` and `app_metadata_tool` tests, stages the SDK
  with `cmake --install --component bamboo-sdk`, and uploads the Windows SDK artifact.
- Changelog and CLI tests run before/independently of the compiled suites, so
  invalid changelogs fail PRs early.

### Release (`.github/workflows/release.yml`)

Triggers on tags `v*.*.*` and on `workflow_dispatch` with a `tag` input
(used by `up deploy` to rebuild/redeploy an existing tag).

1. **verify**: checks out the tag, validates tag == `v` + `VERSION` ==
   changelog version using `up release info`, validates every changelog, runs
   `up` tests, builds Linux and runs `ctest`.
2. **build-linux**: builds and runs `cmake --install --component bamboo-sdk` into a staging prefix,
   packages `bambooui-linux-x64-v<version>.zip` containing
   `bambooui-linux-x64/lib/libbamboo.so`, `include/bamboo/`,
   `lib/pkgconfig/bamboo.pc` and `LICENSE`; uploads it as an artifact.
3. **build-windows**: native MSVC + Ninja build of `bamboo` with vcpkg
   dependencies and cached Dawn, runs `cmake --install --component bamboo-sdk` into a staging prefix
   (RUNTIME → `bin/`, ARCHIVE → `lib/`, headers and pkg-config), and packages
   `bambooui-windows-x64-v<version>.zip` with `bin/bamboo.dll`,
   `lib/bamboo.lib`, `include/bamboo/`, `lib/pkgconfig/bamboo.pc` and
   `LICENSE`.
4. **publish** (`contents: write`, `actions: write`):
   - enables docs sync (`up docs enable --reason "release v<version>"`);
   - extracts the release body with
     `python3 tools/up/changelog.py extract --version <version> --format release`;
   - creates/updates the GitHub Release from the changelog (as a draft while
     uploading assets, then publishes), uploading both SDK zips; auto-generated
     release notes are never used;
   - always runs `up docs disable --best-effort` in a final `if: always()`
     step, including on failure or cancellation, so the docs sync window always
     closes. The website itself is built and uploaded from the local
     `bambooui-web/` checkout (wrangler or the Cloudflare MCP) using docs data
     fetched from this GitHub repository through the GitHub API.

If a release job fails while a draft release exists, `up cancel` deletes that
matching draft and forces docs sync disabled. Published tags, commits and
releases are never rewritten. Redeploying an existing published tag via
`up deploy <version>` updates its assets/notes and docs without touching the
tag commit.

### Website deployment and the docs sync gate

There is **no second GitHub repository** for the website. The Astro site lives
locally in `bambooui-web/` (not committed to this repository) and reads its
documentation and changelogs from this GitHub repository through the GitHub
API (see the next section). Deployments are direct uploads to Cloudflare Pages
(`bambooui-web` project, custom domain `https://bamboui.art`) produced with
wrangler or the Cloudflare MCP.

`./up docs deploy` builds the local website against a git ref and uploads
`dist/` to Cloudflare Pages. It refuses to run while `docs-sync.state` is
disabled unless `--force` is passed. `up docs enable|disable|status` manage the
state; the release workflow enables it before publishing a GitHub Release and
always disables it again in its final step. No website repository, website
token or docs workflow exists: only `CLOUDFLARE_API_TOKEN` is needed for CLI
uploads (and `CLOUDFLARE_ACCOUNT_ID` is already configured as a repository
variable).

## Website docs and changelogs

The Astro website lives locally in `bambooui-web/` (do **not** commit it into
this repository). Its `src/lib/docs.ts` keeps no website-owned copies and uses
only this GitHub repository through the GitHub API:

- At build time it downloads the GitHub repository tarball for
  `DOCS_REPO` at `DOCS_REF` (default repository: `Scrakk-Team/bamboui`;
  `DOCS_REF` defaults to the repository's default branch). `GITHUB_TOKEN` is
  sent when present for private repositories.
- It extracts `docs/en/**/*.md` and `docs/changelog/changelog-*.md`.
- Changelog pages are routed at exactly `/docs/changelog-<version>`
  (slug `changelog-<version>`), listed in the sidebar under **Changelog**,
  newest first, showing the full `## Extended version` / `### Area` content
  with the `<!-- extended -->` marker hidden.
- For offline local development only, setting `DOCS_LOCAL_ROOT` to a main-repo
  `docs/` checkout reads local repo files instead of the GitHub tarball; this
  is never used by CI. Override the repository/branch with `DOCS_REPO` and
  `DOCS_REF`.

## Cloudflare Pages and the docs sync toggle

The Cloudflare Pages project is configured in `.up.json` as
`docs.pages_project` (`bamboui-web`, custom domain `https://bamboui.art`).
Deployments are direct uploads built locally with `up docs deploy` (or the
Cloudflare MCP); no website-owned docs or changelog copies exist.

Canonical docs sync state is the committed file `docs-sync.state` (configured
by `docs.state_file`) on the default branch:

```json
{
  "enabled": false,
  "updated_at": "2026-12-27T00:00:00Z",
  "reason": "initial state"
}
```

Missing or malformed state fails closed (disabled). Commands:

```bash
./up docs status [--json] [--offline]   # local file + remote default-branch state
./up docs enable [--reason "..."]       # commit enabled=true on the default branch
./up docs disable [--reason "..."]      # commit enabled=false (and cancel active docs runs if configured)
./up docs state [--github-output]       # local gate used by workflows
./up docs deploy [ref] [--dry-run] [--force]
```

`enable`/`disable` update the file through the GitHub Contents API so they work
from any fork and from tag checkouts; they commit to the detected default
branch. Both are idempotent (no commit when already in the requested state).
`disable` also cancels any active runs of `docs.workflow` when configured; this
repository leaves `docs.workflow` empty because the website source lives
locally, so no separate GitHub Actions docs workflow is used.

Behavior:

- **Disabled (default):** `up docs deploy` refuses unless `--force` is passed, so
  unreleased API changes can be merged to the default branch without updating
  public docs until a release is prepared.
- **Enabled manually** (`up docs enable`): `up docs deploy [ref]` accepts and
  uploads the website using docs/changelogs fetched from this repository at
  `ref` (default branch by default).
- **During a release:** the publish job enables docs sync, uploads/publishes the
  GitHub Release, then always disables docs sync. To publish the site for a
  release, run `./up docs deploy <tag> --force` (which builds the local
  `bambooui-web/` with `DOCS_REF=<tag>` and uploads to Cloudflare Pages) or use
  the Cloudflare MCP. This is the only automatic window in which docs sync is
  on; it always ends disabled.
- **Failure/cancel:** the publish job's final `if: always()` step disables docs
  sync; `up cancel` also forces disabled, cancels active release runs and
  deletes a matching draft release. The GitHub Release still publishes if
  docs deployment is skipped or fails.

## Forking and customization

1. Fork the repository; `up` detects the fork from `origin` or
   `GITHUB_REPOSITORY` — nothing in scripts or workflows hardcodes
   `Scrakk-Team/bamboui`.
2. Edit `.up.json`: `version_files`, `tag_prefix`, `changelog_url`,
   `docs.pages_project`, `docs.site_url`, `docs.website_dir`,
   `docs.deploy_command`, workflow names, etc.
3. Set `CLOUDFLARE_API_TOKEN` (and `CLOUDFLARE_ACCOUNT_ID`) in the fork's
   repository secrets/variables; create a matching Cloudflare Pages project.
4. Keep the website source local (`docs.website_dir`, default `bambooui-web`);
   it fetches docs/changelogs from your fork via the GitHub API at build time.
   There is no separate website repository or token.
5. `node`/`npm`/`npx` and `wrangler` are only needed for docs deployment;
   `up version`, `changelog`, `doctor` and `status --offline` work with Python 3
   and git alone.

## Honest limits

- Native Windows tests run on `windows-latest` with software rendering where
  available; GPU tests skip when no D3D12/Vulkan device is creatable. The Linux
  `hot_reload` test (POSIX compiler flags) and `app_metadata_tool` test (XDG/
  AppImage staging with `/bin/true`) are excluded on Windows.
- Automatic GitHub Actions deployment of the website is not possible while the
  website source is kept only locally: GitHub Releases and CI run on GitHub,
  while the site is built/uploaded from the local `bambooui-web/` checkout via
  `up docs deploy` or the Cloudflare MCP. `CLOUDFLARE_API_TOKEN` is required for
  that upload.
- Changelog extraction is strict; malformed files fail CI and the release
  workflow instead of producing degraded release notes.
- The docs sync toggle commits `docs-sync.state` to the default branch and
  cancels/reads workflow runs through the GitHub API. Branch protection on the
  default branch must allow the workflow/CLI credentials to write that file
  (or rules must grant a bypass); `up docs disable --best-effort` warns if it
  cannot commit the state.
- The docs loader downloads the main repository tarball through the GitHub API;
  for the private `Scrakk-Team/bamboui` repository it needs a `GITHUB_TOKEN`
  (read-only contents access) when building locally. `DOCS_LOCAL_ROOT` is an
  offline development escape hatch only.