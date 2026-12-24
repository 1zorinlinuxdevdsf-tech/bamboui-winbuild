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

#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace bamboo::hot {

// Detects source edits.
//
// On Linux it uses inotify: the kernel names the file that changed, so a
// reload starts as soon as the editor finishes writing instead of up to a poll
// interval later, and an idle window costs nothing. Elsewhere — or when inotify
// is unavailable — it falls back to the mtime scan, which behaves the same on
// every platform and survives editors that replace files by rename.
class Watcher {
public:
    Watcher(std::vector<std::string> roots, double debounce_ms);
    ~Watcher();
    Watcher(const Watcher&) = delete;
    Watcher& operator=(const Watcher&) = delete;

    // Takes a baseline without reporting the current tree as an edit.
    void prime();
    // True once, after edits have been quiet for the debounce window.
    bool poll();
    // Accepts the current tree as the new baseline (after a reload).
    void mark_clean();

    // True when the kernel reports edits, so the host can wake per frame
    // instead of rescanning a tree on a timer.
    [[nodiscard]] bool event_based() const { return m_event_based; }
    // When the edit now being built was noticed, on the steady clock (0.0
    // before any edit). The host subtracts it to report the whole latency.
    [[nodiscard]] double last_change_ms() const { return m_last_edit_ms; }

private:
    bool scan(); // true when a watched file changed since the baseline
    bool changed();

#if defined(__linux__)
    void watch_tree(const std::filesystem::path& dir, int depth);
    bool drain(); // true when the kernel reported an edit
#endif

    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::filesystem::file_time_type> m_stamps;
    std::chrono::steady_clock::time_point m_last_change{};
    double m_debounce_ms = 90.0;
    double m_last_edit_ms = 0.0;
    bool m_pending = false;
    bool m_event_based = false;
#if defined(__linux__)
    int m_notify = -1;
    std::map<int, std::filesystem::path> m_watches;
#endif
};

} // namespace bamboo::hot
