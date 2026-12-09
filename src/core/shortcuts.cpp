#include <bamboo/core/shortcuts.hpp>

namespace bamboo::shortcuts {

namespace {
constexpr uint32_t kAllShortcuts = shortcut_mask(Shortcut::SelectAll) |
                                   shortcut_mask(Shortcut::Copy) |
                                   shortcut_mask(Shortcut::Cut) |
                                   shortcut_mask(Shortcut::Paste);
uint32_t g_disabled = 0;
} // namespace

bool enabled(Shortcut shortcut) {
    return (g_disabled & shortcut_mask(shortcut)) == 0;
}

void set_enabled(Shortcut shortcut, bool value) {
    if (value) {
        g_disabled &= ~shortcut_mask(shortcut);
    } else {
        g_disabled |= shortcut_mask(shortcut);
    }
}

void set_all_enabled(bool value) { g_disabled = value ? 0 : kAllShortcuts; }

void reset() { g_disabled = 0; }

} // namespace bamboo::shortcuts
