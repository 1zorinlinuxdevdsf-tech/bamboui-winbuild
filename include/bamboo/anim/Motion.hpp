#pragma once
#include <bamboo/anim/anim.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo {

class Ui;

namespace anim {

// Paint-only motion helpers. Each one validates scope/target through Anim,
// stores the runtime key on the node and wires the trigger in the core, so a
// component (or the gallery) only names the clip it wants.
//
// Hover follows the pointer over the node or its ancestors/descendants.
AnimStep motion_hover(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id);

// Press is active while the pointer is down over the node (or drags it).
AnimStep motion_press(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id);

// Click/Toggle: false replays a one-shot pulse (snap 0 -> play 1) on every
// click; true toggles the target between 0 and 1.
AnimStep motion_click(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id,
                      bool toggle = false);

// Looping paint-only clip; phase_offset (0..1) staggers waves across items.
AnimStep motion_loop(Ui& ui, Element& element, std::string_view component,
                     std::string_view role, std::string_view clip_id,
                     float phase_offset = 0.0f);

// Entrance clip: first build starts at 0 and plays once toward 1.
AnimStep motion_enter(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id);

// Manual paint-only clip: the caller drives the returned key (Replay buttons,
// host-triggered exit clips). The node starts at rest.
AnimStep motion_manual(Ui& ui, Element& element, std::string_view component,
                       std::string_view role, std::string_view clip_id);

} // namespace anim
} // namespace bamboo
