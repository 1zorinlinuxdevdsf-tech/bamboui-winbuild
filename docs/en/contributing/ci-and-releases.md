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
   - dispatches the docs workflow pinned to the release tag and waits (best
     effort: a failure warns but does not un-publish the release);
   - always runs `up docs disable --best-effort` in a final `if: always()`
     step, including on failure or cancellation, so the docs sync window always
     closes.

If a release job fails while a draft release exists, `up cancel` deletes that
matching draft and forces docs sync disabled. Published tags, commits and
releases are never rewritten. Redeploying an existing published tag via
`up deploy <version>` updates its assets/notes and docs without touching the
tag commit.

### Docs (`.github/workflows/docs.yml`)

Triggers on default-branch pushes touching `docs/en`, `docs/changelog`,
`docs-sync.state`, `.up.json` or the workflow, and on
`workflow_dispatch` with `docs_ref` (branch/tag/SHA of repo docs/changelog to
publish) and optional `release_tag`.

1. **resolve**: checks out the default branch, reads `docs-sync.state` via
   `up docs state --offline --github-output` (fail-closed), resolves
   `docs.website_repository`, `docs.pages_project` and the docs ref through
   `up config get`. Disabled state means the deploy job is skipped.
2. **deploy**: checks out the website source repository (configured in
   `.up.json`), installs Node dependencies, runs `npm run build` with
   `DOCS_REPO=${{ github.repository }}`, `DOCS_REF=<pinned ref>` and
   `GITHUB_TOKEN` so the website fetches docs/changelogs directly from GitHub,
   then deploys `dist/` to Cloudflare Pages with
   `npx wrangler pages deploy --project-name <pages_project> --branch <default_branch>`.
   Concurrency cancels in-progress docs deploys when a newer one starts.

The workflow needs these repository secrets/variables:

| Name | Kind | Purpose |
| --- | --- | --- |
| `CLOUDFLARE_API_TOKEN` | secret | Cloudflare API token with **Cloudflare Pages: Edit** on the account. |
| `CLOUDFLARE_ACCOUNT_ID` | secret or variable | Cloudflare account ID that owns the Pages project. |
| `WEBSITE_REPO_TOKEN` | secret, optional | Token with read access to the website source repository (`docs.website_repository`), required if that repository is private; can also be a PAT for a public repo in another org. |
| `DOCS_GITHUB_TOKEN` | secret, optional | Token with read access to this repository for private forks; falls back to `GITHUB_TOKEN` (`contents: read`). |

Pushes made by the release workflow's `GITHUB_TOKEN` do not trigger new
workflow runs; that is why the release explicitly dispatches `docs.yml` pinned
to the release tag while docs sync is enabled.

## Website docs and changelogs

The Astro website lives in its own repository (configured as
`docs.website_repository` in `.up.json`; do not commit it into the main
repository). `src/lib/docs.ts` no longer reads website-owned copies:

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
Deployments are direct uploads built by `docs.yml` or `up docs deploy`; no
website-owned docs or changelog copies exist.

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
./up docs disable [--reason "..."]      # commit enabled=false and cancel active docs runs
./up docs state [--github-output]       # local gate used by workflows
./up docs deploy [ref] [--workflow] [--dry-run] [--force]
```

`enable`/`disable` update the file through the GitHub Contents API so they work
from any fork and from tag checkouts; they commit to the detected default
branch. Both are idempotent (no commit when already in the requested state).
`disable` also cancels active `docs.yml` runs so an in-flight deploy cannot
publish after the toggle is turned off.

Behavior:

- **Disabled (default):** commits to the default branch (for example unreleased
  API changes) run the docs workflow, resolve the state gate to `false` and skip
  deployment, so public docs do not change. `up docs deploy` refuses unless
  `--force` is passed.
- **Enabled manually** (`up docs enable`): the state commit itself is pushed to
  the default branch, so the docs workflow builds and deploys docs from that
  commit (`DOCS_REF=github.sha`). Later default-branch pushes touching docs also
  deploy. If an API-created commit does not trigger the workflow in your setup,
  run `./up docs deploy --workflow` after enabling.
- **During a release:** the publish job enables docs sync, uploads/publishes the
  GitHub Release, dispatches `docs.yml` with `DOCS_REF=<release tag>` so public
  docs show exactly the released content (including its new
  `changelog-<version>.md`), then always disables docs sync. This is the only
  automatic window in which docs sync is on; it always ends disabled.
- **Failure/cancel:** the publish job's final `if: always()` step disables docs
  sync; `up cancel` also forces disabled, cancels active release/docs runs and
  deletes a matching draft release. If the docs dispatch itself fails (for
  example missing Cloudflare secrets), the GitHub Release stays published and a
  GitHub Actions warning is emitted; docs sync still ends disabled so main does
  not leak unreleased changes.

## Forking and customization

1. Fork the repository; `up` detects the fork from `origin` or
   `GITHUB_REPOSITORY` — nothing in scripts or workflows hardcodes
   `Scrakk-Team/bamboui`.
2. Edit `.up.json`: `version_files`, `tag_prefix`, `changelog_url`,
   `docs.pages_project`, `docs.site_url`, `docs.website_repository`,
   `docs.website_dir`, `docs.deploy_command`, workflow names, etc.
3. Set `CLOUDFLARE_API_TOKEN`, `CLOUDFLARE_ACCOUNT_ID` and (if needed)
   `WEBSITE_REPO_TOKEN` in the fork's repository secrets; create a matching
   Cloudflare Pages project and a website repository (or set
   `docs.website_repository` to your own).
4. Keep website docs/changelogs out of the website repository; they are fetched
   from your fork at build time.
5. `node`/`npm`/`npx` and `wrangler` are only needed for docs deployment;
   `up version`, `changelog`, `doctor` and `status --offline` work with Python 3
   and git alone.

## Honest limits

- Native Windows tests run on `windows-latest` with software rendering where
  available; GPU tests skip when no D3D12/Vulkan device is creatable. The Linux
  `hot_reload` test (POSIX compiler flags) and `app_metadata_tool` test (XDG/
  AppImage staging with `/bin/true`) are excluded on Windows.
- The docs workflow requires the website source repository to be reachable on
  GitHub and Cloudflare Pages credentials to be configured as secrets; without
  them the release still publishes artifacts but reports a docs deploy warning.
- Changelog extraction is strict; malformed files fail CI and the release
  workflow instead of producing degraded release notes.
- The docs sync toggle commits `docs-sync.state` to the default branch and
  cancels/reads workflow runs through the GitHub API. Branch protection on the
  default branch must allow the workflow/CLI credentials to write that file
  (or rules must grant a bypass); `up docs disable --best-effort` warns if it
  cannot commit the state.
- The configured website source repository (`docs.website_repository`) must
  exist on GitHub and be readable with `WEBSITE_REPO_TOKEN` (or be public) for
  the automated docs workflow; until it is pushed, use the local build and
  wrangler/API deployment documented above.