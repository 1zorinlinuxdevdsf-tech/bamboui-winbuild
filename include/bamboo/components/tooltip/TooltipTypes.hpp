#pragma once
#include <bamboo/components/shadow/ShadowProps.hpp>

#include <string>

namespace bamboo::tooltip {

// A small floating label. Position is supplied by tooltip::show (or by the
// caller with Element::absolute); this struct owns only content and paint.
struct TooltipProps {
    std::string value{"Tooltip"};
    float size = 13.0f;
    std::string weight{"regular"};
    // Smaller type and padding; radius and colors remain fully configurable.
    bool compact = false;
    // Seconds the pointer must stay over the target before the tooltip opens.
    float delay = 0.4f;

    // 0 means intrinsic size. Width is the outer box, padding included.
    float width = 0.0f;
    float height = 0.0f;
    float padding_x = 10.0f;
    float padding_y = 6.0f;

    std::string background{}; // empty = theme.surface_alt
    std::string text_color{}; // empty = theme.fg

    bool border = true;
    float border_width = 1.0f;
    std::string border_color{}; // empty = theme.border

    // Uniform radius; 0 means square.
    float radius = 8.0f;
    // Per-corner overrides. -1 means "use radius".
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    // A floating label is exactly what a shadow is for.
    shadow::ShadowProps shadow{};
};

} // namespace bamboo::tooltip
