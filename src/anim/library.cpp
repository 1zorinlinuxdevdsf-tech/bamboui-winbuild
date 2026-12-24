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

#include "library.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace bamboo::anim {

namespace {

namespace fs = std::filesystem;

std::vector<fs::path> executable_roots() {
    std::vector<fs::path> roots;
#if defined(__unix__) || defined(__APPLE__)
    std::error_code error;
    const fs::path self = fs::read_symlink("/proc/self/exe", error);
    if (!error) {
        roots.push_back(self.parent_path());
        // A build tree keeps assets/ next to the binary; a source checkout has
        // it one level up when the window is launched from build/.
        roots.push_back(self.parent_path().parent_path());
    }
#endif
    return roots;
}

bool read_text(const fs::path& path, std::string* text) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    text->assign((std::istreambuf_iterator<char>(stream)),
                 std::istreambuf_iterator<char>());
    return true;
}

// Content hash: an editor that preserves mtime (or a same-size rewrite) still
// counts as a change, and a failed write re-reads on the next poll.
std::string fingerprint(const std::string& text) {
    uint64_t hash = 1469598103934665603ull;
    for (const unsigned char byte : text) {
        hash ^= uint64_t(byte);
        hash *= 1099511628211ull;
    }
    return std::to_string(hash);
}

std::vector<fs::path> resolve_roots(std::string_view asset_root) {
    std::vector<fs::path> roots;
    if (!asset_root.empty()) {
        roots.emplace_back(fs::path(asset_root));
    } else {
        roots.emplace_back("animations");
        for (const fs::path& root : executable_roots()) {
            roots.push_back(root / "animations");
        }
    }

    // The same folder often shows up twice (cwd and next to the executable);
    // loading it twice would only re-log every override.
    std::vector<fs::path> unique_roots;
    for (const fs::path& root : roots) {
        std::error_code error;
        const fs::path canonical = fs::weakly_canonical(root, error);
        if (error) continue;
        if (std::find(unique_roots.begin(), unique_roots.end(), canonical) !=
            unique_roots.end()) {
            continue;
        }
        unique_roots.push_back(canonical);
    }
    return unique_roots;
}

} // namespace

void Library::insert(Clip clip, bool override_existing) {
    const auto existing = m_clips.find(clip.id);
    if (existing != m_clips.end()) {
        if (!override_existing) return;

        existing->second = std::move(clip);
        return;
    }
    m_clips.emplace(clip.id, std::move(clip));
}

std::vector<Library::DiskFile> Library::scan() const {
    std::vector<DiskFile> files;
    for (const fs::path& root : m_roots) {
        std::error_code error;
        if (!fs::is_directory(root, error)) continue;

        for (fs::recursive_directory_iterator it(
                 root, fs::directory_options::skip_permission_denied, error),
             end;
             it != end; it.increment(error)) {
            if (error) break;
            if (!it->is_regular_file(error)) continue;
            const fs::path& path = it->path();
            if (path.extension() != ".json") continue;

            DiskFile file;
            file.path = path.string();
            if (!read_text(path, &file.text)) {
                BAMBOO_WARN("anim: cannot read '%s'", file.path.c_str());
                continue;
            }
            file.hash = fingerprint(file.text);
            files.push_back(std::move(file));
        }
    }

    // Directory iteration order is not stable; sorting keeps override order
    // deterministic when two files (incorrectly) share an id.
    std::sort(files.begin(), files.end(),
              [](const DiskFile& a, const DiskFile& b) { return a.path < b.path; });
    return files;
}

void Library::apply(const std::vector<DiskFile>& files) {
    std::map<std::string, Clip, std::less<>> previous = std::move(m_clips);
    m_clips.clear();

    for (const SourceJson& source : embedded_clips()) {
        std::string error;
        auto clip = parse_clip(source.json, &error);
        if (!clip) {
            BAMBOO_WARN("anim: embedded '%s' is invalid: %s", source.path, error.c_str());
            continue;
        }
        clip->source = source.path;
        insert(std::move(*clip), false);
    }

    for (const DiskFile& file : files) {
        std::string error;
        auto clip = parse_clip(file.text, &error);
        if (!clip) {
            BAMBOO_WARN("anim: '%s' is invalid: %s", file.path.c_str(), error.c_str());
            // A half-written save must not erase a working clip.
            for (const auto& [id, old] : previous) {
                if (old.source == file.path) m_clips[id] = old;
            }
            continue;
        }
        clip->source = file.path;
        insert(std::move(*clip), true);
    }
}

void Library::load(std::string_view asset_root) {
    m_roots = resolve_roots(asset_root);
    std::vector<DiskFile> files = scan();

    m_hashes.clear();
    for (const DiskFile& file : files) m_hashes[file.path] = file.hash;
    apply(files);


}

bool Library::reload_if_changed() {
    std::vector<DiskFile> files = scan();

    std::map<std::string, std::string, std::less<>> hashes;
    for (const DiskFile& file : files) hashes[file.path] = file.hash;
    if (hashes == m_hashes) return false;

    apply(files);
    m_hashes = std::move(hashes);
    BAMBOO_INFO("anim: %zu clip(s) after reload", m_clips.size());
    return true;
}

const Clip* Library::find(std::string_view id) const {
    const auto it = m_clips.find(std::string(id));
    return it == m_clips.end() ? nullptr : &it->second;
}

std::vector<const Clip*> Library::clips() const {
    std::vector<const Clip*> out;
    out.reserve(m_clips.size());
    for (const auto& [id, clip] : m_clips) {
        (void)id;
        out.push_back(&clip);
    }
    return out;
}

} // namespace bamboo::anim
