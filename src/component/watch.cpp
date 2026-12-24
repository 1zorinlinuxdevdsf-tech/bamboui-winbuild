// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include "watch.hpp"

#include <bamboo/component/manifest.hpp>
#include <bamboo/core/log.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace bamboo {

namespace {

namespace fs = std::filesystem;

double now_seconds() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

std::vector<fs::path> executable_roots() {
    std::vector<fs::path> roots;
#if defined(__unix__) || defined(__APPLE__)
    std::error_code error;
    const fs::path self = fs::read_symlink("/proc/self/exe", error);
    if (!error) {
        roots.push_back(self.parent_path());
        // A checkout keeps components/ one level above build/.
        roots.push_back(self.parent_path().parent_path());
    }
#endif
    return roots;
}

std::vector<fs::path> resolve_roots(std::string_view components_root) {
    std::vector<fs::path> roots;
    if (!components_root.empty()) {
        roots.emplace_back(fs::path(components_root));
    } else {
        roots.emplace_back("components");
        for (const fs::path& root : executable_roots()) roots.push_back(root / "components");
    }

    std::vector<fs::path> unique_roots;
    for (const fs::path& root : roots) {
        std::error_code error;
        const fs::path canonical = fs::weakly_canonical(root, error);
        if (error) continue;
        if (std::find(unique_roots.begin(), unique_roots.end(), canonical) != unique_roots.end()) {
            continue;
        }
        unique_roots.push_back(canonical);
    }
    return unique_roots;
}

bool read_text(const fs::path& path, std::string* text) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    text->assign((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return true;
}

// Content hash: an editor that preserves mtime, or a same-size rewrite, still
// counts as a change.
std::string fingerprint(const std::string& text) {
    uint64_t hash = 1469598103934665603ull;
    for (const unsigned char byte : text) {
        hash ^= uint64_t(byte);
        hash *= 1099511628211ull;
    }
    return std::to_string(hash);
}

} // namespace

void ManifestWatcher::set_root(std::string_view components_root) {
    m_roots = resolve_roots(components_root);
    m_hashes.clear();
    m_primed = false;
}

void ManifestWatcher::attach(ComponentRegistry& registry) {
    if (m_registry == &registry) return;
    m_registry = &registry;
    m_hashes.clear();
    m_primed = false;
    if (m_roots.empty()) m_roots = resolve_roots({});
}

void ManifestWatcher::clear() {
    m_registry = nullptr;
    m_roots.clear();
    m_hashes.clear();
    m_primed = false;
}

std::vector<ManifestWatcher::File> ManifestWatcher::scan() const {
    std::vector<File> files;
    for (const fs::path& root : m_roots) {
        std::error_code error;
        if (!fs::is_directory(root, error)) continue;

        for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied,
                                       error),
             end;
             it != end; it.increment(error)) {
            if (error) break;
            if (!it->is_directory(error)) continue;

            const fs::path manifest = it->path() / "data" / "component.json";
            if (!fs::is_regular_file(manifest, error)) continue;

            File file;
            file.path = manifest.string();
            file.folder = it->path().filename().string();
            if (!read_text(manifest, &file.text)) {
                BAMBOO_WARN("component: cannot read '%s'", file.path.c_str());
                continue;
            }
            file.hash = fingerprint(file.text);
            files.push_back(std::move(file));
        }
    }

    std::sort(files.begin(), files.end(),
              [](const File& a, const File& b) { return a.path < b.path; });
    return files;
}

bool ManifestWatcher::poll(bool force) {
    if (!m_registry || m_roots.empty()) return false;

    const double now = now_seconds();
    // Scanning and hashing every manifest four times a second showed up as
    // background CPU jitter; manifests are an editing-time asset, not a frame.
    if (!force && now - m_last_poll < 1.0) return false;
    m_last_poll = now;

    std::vector<File> files = scan();
    std::map<std::string, std::string, std::less<>> hashes;
    for (const File& file : files) hashes[file.path] = file.hash;

    if (!m_primed) {
        m_hashes = std::move(hashes);
        m_primed = true;
        return false;
    }
    if (hashes == m_hashes) return false;

    bool changed = false;
    for (const File& file : files) {
        const auto previous = m_hashes.find(file.path);
        if (previous != m_hashes.end() && previous->second == file.hash) continue;

        std::string error;
        auto manifest = parse_manifest(file.text, &error);
        if (manifest && manifest->id != file.folder) {
            error = "id '" + manifest->id + "' must match the folder name";
            manifest.reset();
        }
        if (!manifest) {
            BAMBOO_WARN("component '%s': manifest reload rejected: %s", file.folder.c_str(),
                        error.c_str());
            continue;
        }
        if (!m_registry->update_manifest(std::move(*manifest), &error)) {
            BAMBOO_WARN("component '%s': manifest reload rejected: %s", file.folder.c_str(),
                        error.c_str());
            continue;
        }
        BAMBOO_INFO("component '%s': manifest re-read from %s", file.folder.c_str(),
                    file.path.c_str());
        changed = true;
    }
    // Store the new hashes even for a rejected edit: it is reported once, and
    // the next save retries it.
    m_hashes = std::move(hashes);
    return changed;
}

} // namespace bamboo
