#include <bamboo/core/hot_module.hpp>

#include <atomic>
#include <cstring>

namespace bamboo::hot {
namespace {

// Fixed, so `live` never allocates and never locks: a reload happens when a
// person saves a file, a frame happens sixty times a second.
constexpr int kSlots = 8;

struct Slot {
    // Written once, before the slot becomes visible through g_used.
    std::atomic<const char*> name{nullptr};
    std::atomic<void*> fn{nullptr};
};

Slot g_slots[kSlots];
std::atomic<int> g_used{0};

} // namespace

void* lookup_live(const char* name) {
    if (!name) return nullptr;
    const int used = g_used.load(std::memory_order_acquire);
    for (int i = 0; i < used; ++i) {
        const char* slot_name = g_slots[i].name.load(std::memory_order_acquire);
        if (slot_name && std::strcmp(slot_name, name) == 0) {
            return g_slots[i].fn.load(std::memory_order_acquire);
        }
    }
    return nullptr;
}

void publish_live(const char* name, void* address) {
    if (!name) return;
    const int used = g_used.load(std::memory_order_acquire);
    for (int i = 0; i < used; ++i) {
        const char* slot_name = g_slots[i].name.load(std::memory_order_acquire);
        if (slot_name && std::strcmp(slot_name, name) == 0) {
            g_slots[i].fn.store(address, std::memory_order_release);
            return;
        }
    }
    if (used >= kSlots) return;

    // The name outlives the caller's string: a module's literal, a config
    // string that may be reallocated, whatever. One copy per entry point.
    const size_t length = std::strlen(name);
    char* copy = new char[length + 1];
    std::memcpy(copy, name, length + 1);

    g_slots[used].name.store(copy, std::memory_order_release);
    g_slots[used].fn.store(address, std::memory_order_release);
    g_used.store(used + 1, std::memory_order_release);
}

void clear_live() {
    const int used = g_used.load(std::memory_order_acquire);
    for (int i = 0; i < used; ++i) {
        g_slots[i].fn.store(nullptr, std::memory_order_release);
    }
}

} // namespace bamboo::hot
