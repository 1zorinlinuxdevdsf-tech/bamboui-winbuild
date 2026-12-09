#pragma once
#include <functional>

namespace bamboo::slider {

enum class SliderShape {
    Oval, // fully rounded track and thumb (default)
    Cube, // rectangular track and thumb; radius controls their corners
};

enum class SliderOrientation {
    Horizontal,
    Vertical,
};

// Range control. The typed API accepts an on_change callback; the
// registry/Props path still renders the same track and thumb. For a vertical
// slider `width` is the control thickness and `height` is the travel length.
struct SliderProps {
    float value = 0.0f;
    float min = 0.0f;
    float max = 100.0f;
    // 0 makes the slider continuous; otherwise values snap to this increment.
    float step = 1.0f;

    // Width of the whole control, including the track and thumb travel.
    float width = 240.0f;
    float height = 28.0f;
    float track_height = 4.0f;
    float thumb_size = 16.0f;

    SliderShape shape = SliderShape::Oval;
    // Corner radius used by SliderShape::Cube. Ignored by the oval shape.
    // < 0 asks the theme for radius_xs.
    float radius = -1.0f;

    bool disabled = false;
    std::function<void(float)> on_change{};
    SliderOrientation orientation = SliderOrientation::Horizontal;
};

} // namespace bamboo::slider
