#pragma once
#include <bamboo/components/scroll/ScrollTypes.hpp>
#include <string>

namespace bamboo::containers {

// A layout/paint shell. Its children are appended with Element::child, so a
// container can host buttons, inputs, text or other containers.
struct ContainersProps {
    float width = 0.0f;  // 0 = let the parent decide (stretch/intrinsic)
    float height = 0.0f; // 0 = fit content
    float padding = 0.0f;
    float gap = 0.0f;

    std::string direction{"column"}; // row / column
    std::string align{"stretch"};    // start / center / end / stretch

    std::string background{}; // empty = transparent

    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};

    // Uniform radius; 0 means square.
    float radius = 0.0f;
    // Per-corner overrides. -1 means "use radius".
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    // Enabled by default; only shows a bar when the fixed viewport overflows.
    scroll::ScrollProps scroll{};
};

} // namespace bamboo::containers
