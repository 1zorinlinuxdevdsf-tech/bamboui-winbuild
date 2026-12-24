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

#include <bamboo/core/state.hpp>

#include <bamboo/core/log.hpp>

namespace bamboo {
namespace {

const char* kind_name(int kind) {
    switch (kind) {
        case 0: return "float";
        case 1: return "int";
        case 2: return "bool";
        default: return "string";
    }
}

} // namespace

State::Slot& State::writable(std::string_view key, Kind kind) {
    Slot& slot = m_slots[std::string(key)];
    if (slot.kind != kind && (slot.number != 0.0 || !slot.text.empty())) {
        // The key changed type between two versions of the view. Resetting is
        // safer than reinterpreting the bytes, and it keeps the reload alive.
        BAMBOO_WARN("state '%s': %s overwritten as %s", std::string(key).c_str(),
                    kind_name(int(slot.kind)), kind_name(int(kind)));
        slot.number = 0.0;
        slot.text.clear();
    }
    slot.kind = kind;
    return slot;
}

const State::Slot* State::readable(std::string_view key, Kind kind) const {
    const auto it = m_slots.find(key);
    if (it == m_slots.end()) return nullptr;
    if (it->second.kind != kind) {
        BAMBOO_WARN("state '%s' is %s, read as %s", std::string(key).c_str(),
                    kind_name(int(it->second.kind)), kind_name(int(kind)));
        return nullptr;
    }
    return &it->second;
}

void State::record_read(std::string_view key) const {
    if (!m_read_tracking) return;
    for (const std::string& seen : m_build_reads) {
        if (seen == key) return;
    }
    m_build_reads.emplace_back(key);
}

void State::begin_read_tracking() const {
    m_build_reads.clear();
    m_read_tracking = true;
}

void State::end_read_tracking() const { m_read_tracking = false; }

bool State::read_in_build(std::string_view key) const {
    for (const std::string& seen : m_build_reads) {
        if (seen == key) return true;
    }
    return false;
}

float State::get_float(std::string_view key, float fallback) const {
    record_read(key);
    const Slot* slot = readable(key, Kind::Float);
    return slot ? float(slot->number) : fallback;
}

int State::get_int(std::string_view key, int fallback) const {
    record_read(key);
    const Slot* slot = readable(key, Kind::Int);
    return slot ? int(slot->number) : fallback;
}

bool State::get_bool(std::string_view key, bool fallback) const {
    record_read(key);
    const Slot* slot = readable(key, Kind::Bool);
    return slot ? slot->number != 0.0 : fallback;
}

std::string State::get_string(std::string_view key, std::string_view fallback) const {
    record_read(key);
    const Slot* slot = readable(key, Kind::String);
    return slot ? slot->text : std::string(fallback);
}

void State::set_float(std::string_view key, float value) {
    writable(key, Kind::Float).number = double(value);
    notify_key(key);
}

void State::set_int(std::string_view key, int value) {
    writable(key, Kind::Int).number = double(value);
    notify_key(key);
}

void State::set_bool(std::string_view key, bool value) {
    writable(key, Kind::Bool).number = value ? 1.0 : 0.0;
    notify_key(key);
}

void State::set_string(std::string_view key, std::string_view value) {
    writable(key, Kind::String).text.assign(value);
    notify_key(key);
}

bool State::has(std::string_view key) const { return m_slots.find(key) != m_slots.end(); }

void State::erase(std::string_view key) { m_slots.erase(std::string(key)); }

void State::clear() { m_slots.clear(); }

size_t State::size() const { return m_slots.size(); }

void State::notify() {
    if (m_change) m_change();
}

void State::notify_key(std::string_view key) {
    if (m_key_change) m_key_change(key);
    else if (m_change) m_change();
}

} // namespace bamboo
