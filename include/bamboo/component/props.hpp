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
#include <map>
#include <string>
#include <string_view>
#include <variant>

namespace bamboo {

// Unopinionated property bag. The core never knows a component's schema: it
// carries whatever data/component.json declares and hands it to the builder.
class Props {
public:
    using Value = std::variant<std::string, double, bool>;
    using Map = std::map<std::string, Value, std::less<>>;

    Props& set(std::string key, std::string value) {
        m_values[std::move(key)] = std::move(value);
        return *this;
    }
    Props& set(std::string key, const char* value) {
        return set(std::move(key), std::string(value ? value : ""));
    }
    Props& set(std::string key, double value) {
        m_values[std::move(key)] = value;
        return *this;
    }
    Props& set(std::string key, int value) { return set(std::move(key), double(value)); }
    Props& set(std::string key, bool value) {
        m_values[std::move(key)] = value;
        return *this;
    }
    Props& set(std::string key, Value value) {
        m_values[std::move(key)] = std::move(value);
        return *this;
    }

    [[nodiscard]] bool has(std::string_view key) const {
        return m_values.find(key) != m_values.end();
    }

    [[nodiscard]] std::string string(std::string_view key, std::string_view fallback = {}) const {
        const Value* value = find(key);
        if (value) {
            if (const auto* text = std::get_if<std::string>(value)) return *text;
        }
        return std::string(fallback);
    }

    [[nodiscard]] double number(std::string_view key, double fallback = 0.0) const {
        const Value* value = find(key);
        if (value) {
            if (const auto* number = std::get_if<double>(value)) return *number;
        }
        return fallback;
    }

    [[nodiscard]] bool boolean(std::string_view key, bool fallback = false) const {
        const Value* value = find(key);
        if (value) {
            if (const auto* flag = std::get_if<bool>(value)) return *flag;
        }
        return fallback;
    }

    [[nodiscard]] const Map& values() const { return m_values; }

    friend bool operator==(const Props&, const Props&) = default;

    // Explicit props win over the manifest defaults.
    void merge(const Props& overrides) {
        for (const auto& [key, value] : overrides.m_values) m_values[key] = value;
    }

    void merge_missing(const Props& defaults) {
        for (const auto& [key, value] : defaults.m_values) {
            if (!has(key)) m_values[key] = value;
        }
    }

private:
    [[nodiscard]] const Value* find(std::string_view key) const {
        const auto it = m_values.find(key);
        return it == m_values.end() ? nullptr : &it->second;
    }

    Map m_values;
};

} // namespace bamboo
