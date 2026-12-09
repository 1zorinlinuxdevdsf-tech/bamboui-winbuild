#pragma once
#include <functional>
#include <string>

namespace bamboo::checkbox {

// A square checkmark control. Colors are strings so the manifest stays
// renderer-agnostic; empty means "use the theme". `check` accepts an icon-pack
// name ("lucide:check"), a raw "<svg ...>" string, or an empty value for the
// built-in tick.
struct CheckboxProps {
    bool checked = false;

    // Side of the square box, in logical px.
    float size = 18.0f;
    // Corner radius. < 0 asks the theme for radius_xs; 0 keeps the box
    // square. Clamped to half the size either way.
    float radius = -1.0f;

    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};

    std::string check{};
    // Side of the tick inside the box. 0 derives it from `size` and
    // `check_scale`; a positive value wins over the scale. Clamped to the box.
    float check_size = 0.0f;
    // Tick side as a fraction of the box, used when `check_size` is 0. 0.68 by
    // default, so 1.0 reaches the box edge.
    float check_scale = 0.68f;
    std::string check_color{};

    bool disabled = false;

    // Called with the next value when the box is clicked. The control is
    // controlled: rebuild it with `checked` set to the reported value.
    std::function<void(bool)> on_change{};
};

} // namespace bamboo::checkbox
