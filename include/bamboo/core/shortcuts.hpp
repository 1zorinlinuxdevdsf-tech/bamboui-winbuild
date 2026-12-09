#pragma once
#include <cstdint>

namespace bamboo {

// Core editing shortcuts handled by the host. They can be disabled globally or
// per node (for example, `input.disable_shortcut(Shortcut::SelectAll)`).
enum class Shortcut : uint8_t {
    SelectAll = 0,
    Copy = 1,
    Cut = 2,
    Paste = 3,
};

[[nodiscard]] constexpr uint32_t shortcut_mask(Shortcut shortcut) {
    return 1u << static_cast<uint32_t>(shortcut);
}

namespace shortcuts {

[[nodiscard]] bool enabled(Shortcut shortcut);
void set_enabled(Shortcut shortcut, bool enabled);
void set_all_enabled(bool enabled);
void reset();

} // namespace shortcuts

} // namespace bamboo
