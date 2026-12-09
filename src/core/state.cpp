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

float State::get_float(std::string_view key, float fallback) const {
    const Slot* slot = readable(key, Kind::Float);
    return slot ? float(slot->number) : fallback;
}

int State::get_int(std::string_view key, int fallback) const {
    const Slot* slot = readable(key, Kind::Int);
    return slot ? int(slot->number) : fallback;
}

bool State::get_bool(std::string_view key, bool fallback) const {
    const Slot* slot = readable(key, Kind::Bool);
    return slot ? slot->number != 0.0 : fallback;
}

std::string State::get_string(std::string_view key, std::string_view fallback) const {
    const Slot* slot = readable(key, Kind::String);
    return slot ? slot->text : std::string(fallback);
}

void State::set_float(std::string_view key, float value) {
    writable(key, Kind::Float).number = double(value);
    notify();
}

void State::set_int(std::string_view key, int value) {
    writable(key, Kind::Int).number = double(value);
    notify();
}

void State::set_bool(std::string_view key, bool value) {
    writable(key, Kind::Bool).number = value ? 1.0 : 0.0;
    notify();
}

void State::set_string(std::string_view key, std::string_view value) {
    writable(key, Kind::String).text.assign(value);
    notify();
}

bool State::has(std::string_view key) const { return m_slots.find(key) != m_slots.end(); }

void State::erase(std::string_view key) { m_slots.erase(std::string(key)); }

void State::clear() { m_slots.clear(); }

size_t State::size() const { return m_slots.size(); }

void State::notify() {
    if (m_change) m_change();
}

} // namespace bamboo
