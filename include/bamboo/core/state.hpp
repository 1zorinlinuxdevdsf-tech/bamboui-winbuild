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
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

// Application state owned by the host, not by the code that draws the UI.
//
// A view runs inside a reloadable module: anything it keeps in a local, a
// static, or a captured signal dies with that module. Values stored here live
// in the window for as long as the window exists, so editing the view and
// reloading keeps sliders, filters and fields where the user left them.
//
// The API is plain data on purpose. A template store would bake every
// instantiation into the module and make swaps depend on layout agreement;
// four typed accessors keep the boundary at strings and numbers.
class State {
public:
    using ChangeHook = std::function<void()>;

    [[nodiscard]] float get_float(std::string_view key, float fallback = 0.0f) const;
    [[nodiscard]] int get_int(std::string_view key, int fallback = 0) const;
    [[nodiscard]] bool get_bool(std::string_view key, bool fallback = false) const;
    [[nodiscard]] std::string get_string(std::string_view key,
                                         std::string_view fallback = {}) const;

    void set_float(std::string_view key, float value);
    void set_int(std::string_view key, int value);
    void set_bool(std::string_view key, bool value);
    void set_string(std::string_view key, std::string_view value);

    [[nodiscard]] bool has(std::string_view key) const;
    void erase(std::string_view key);
    void clear();
    [[nodiscard]] size_t size() const;

    // Installed by the host so a write repaints on its own.
    void on_change(ChangeHook hook) { m_change = std::move(hook); }
    // Source-aware variant: receives the written key so a host with retained
    // bindings can update only the bound nodes (and keep the classic rebuild
    // for keys the view reads during build()). Calls m_key_change when set;
    // otherwise falls back to on_change().
    using KeyChangeHook = std::function<void(std::string_view)>;
    void on_key_change(KeyChangeHook hook) { m_key_change = std::move(hook); }
    void notify();
    void notify_key(std::string_view key);

    // Build-time read tracking for retained State bindings. While tracking is
    // active every get_* records the key; the host brackets build() with
    // begin_read_tracking()/end_read_tracking() and asks read_in_build() when a
    // key changes: keys read by the view keep the full rebuild path, keys that
    // are only consumed by bindings can update retained nodes in place.
    void begin_read_tracking() const;
    void end_read_tracking() const;
    [[nodiscard]] bool read_in_build(std::string_view key) const;

private:
    enum class Kind : uint8_t { Float, Int, Bool, String };

    struct Slot {
        Kind kind = Kind::Float;
        double number = 0.0;
        std::string text{};
    };

    void record_read(std::string_view key) const;
    Slot& writable(std::string_view key, Kind kind);
    [[nodiscard]] const Slot* readable(std::string_view key, Kind kind) const;

    std::map<std::string, Slot, std::less<>> m_slots;
    ChangeHook m_change{};
    KeyChangeHook m_key_change{};
    mutable bool m_read_tracking = false;
    mutable std::vector<std::string> m_build_reads;
};

} // namespace bamboo
