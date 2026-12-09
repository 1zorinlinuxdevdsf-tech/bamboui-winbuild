#pragma once
#include <cstdint>

namespace bamboo {

enum class PointerButton : uint8_t { None, Left, Right, Middle };
enum class PointerAction : uint8_t { Move, Down, Up, Leave, Scroll };

struct PointerEvent {
    PointerAction action = PointerAction::Move;
    PointerButton button = PointerButton::None;
    float x = 0.0f;
    float y = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
};

struct KeyEvent {
    int key = 0;
    uint32_t codepoint = 0;
    bool is_char = false;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
};

} // namespace bamboo
