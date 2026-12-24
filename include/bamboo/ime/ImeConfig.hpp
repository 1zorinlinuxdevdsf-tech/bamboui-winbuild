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

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::ime::defaults {

inline constexpr bool kEnabled = true;
inline constexpr const char* kBackend = "auto";
inline constexpr const char* kIbusServiceName = "org.freedesktop.IBus";
inline constexpr const char* kIbusObjectPath = "/org/freedesktop/IBus";
inline constexpr const char* kIbusClientName = "BambooUI";
inline constexpr int kIbusConnectTimeoutMs = 500;
inline constexpr int kIbusCallTimeoutMs = 100;
inline constexpr bool kPreeditVisible = true;
inline constexpr bool kPreeditUnderline = true;
inline constexpr int kMaxSurroundingChars = 4000;
inline constexpr int kCallTimeoutMinimumMs = 1;
inline constexpr int kCallTimeoutMaximumMs = 10000;

} // namespace bamboo::ime::defaults

namespace bamboo::ime {

struct ImeIbusConfig {
    // Empty = discover: IBUS_ADDRESS env, ~/.config/ibus/bus/<machine-id>-<display>,
    // then the session bus fallback.
    std::string address{};
    std::string service_name{defaults::kIbusServiceName};
    std::string object_path{defaults::kIbusObjectPath};
    std::string client_name{defaults::kIbusClientName};
    int connect_timeout_ms = defaults::kIbusConnectTimeoutMs;
    int call_timeout_ms = defaults::kIbusCallTimeoutMs;
};

struct ImePreeditUiConfig {
    bool visible = defaults::kPreeditVisible;
    bool underline = defaults::kPreeditUnderline;
};

// Data-driven IME configuration. Every default has a name in
// bamboo::ime::defaults; parse/validation lives in src/ime/config.cpp and the
// keys are documented in docs/en/guides/input-ime.md.
struct ImeConfig {
    bool enabled = defaults::kEnabled;
    // Backend id. "auto" walks `auto_order`; "none" disables protocol work.
    // Other registered names: "ibus", "xim", "fake", plus "windows"/"macos"
    // on their platforms. Unknown names fail at backend resolution.
    std::string backend = defaults::kBackend;
    std::vector<std::string> auto_order{"ibus", "xim", "windows", "macos", "none"};
    ImeIbusConfig ibus{};
    ImePreeditUiConfig preedit{};
    // Maximum surrounding text kept when reporting to the IME (in characters,
    // 0 = unlimited). Keeps huge documents cheap to send.
    int max_surrounding_chars = defaults::kMaxSurroundingChars;

    static ImeConfig defaults();

    // Accepts either {"ime": { ... }} or the ime object directly.
    static bool from_json_text(std::string_view json_text, ImeConfig& out,
                               std::string* error = nullptr);
    static bool from_file(const std::string& path, ImeConfig& out,
                          std::string* error = nullptr);

    // Applies BAMBOO_IME* environment overrides in place. Returns false and
    // sets `error` when a value has the wrong type/range.
    bool apply_env(std::string* error = nullptr);

    // Loads BAMBOO_IME_CONFIG (if set) then applies env overrides.
    static bool load_from_env(ImeConfig& out, std::string* error = nullptr);

    // Schema validation: checks types/ranges and rejects unknown keys.
    bool validate(std::string* error = nullptr) const;
};

} // namespace bamboo::ime
