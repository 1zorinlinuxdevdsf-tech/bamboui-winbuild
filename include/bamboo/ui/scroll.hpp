#pragma once
#include <bamboo/ui/color.hpp>
#include <cstdint>

namespace bamboo {

enum class ScrollbarMode : uint8_t {
    Auto,   // visible only while the content overflows
    Always, // visible even when the content fits
    Hover,  // visible only while the pointer is over the scrollbar
    Hidden, // never visible, but wheel scrolling still works
};

enum class ScrollbarSide : uint8_t { Right, Left };

// Which axis a viewport scrolls on. Horizontal scrolling applies to column
// containers, where the cross axis is the width; the bar sits at the bottom.
enum class ScrollAxis : uint8_t { Vertical, Horizontal, Both };

// When the scrollbar becomes visible. `Inherit` uses the app default set with
// bamboo::scroll::set_reveal_on_container_hover_default().
enum class ScrollbarReveal : uint8_t {
    Inherit,
    Visible,
    OnContainerHover,
};

namespace scroll {

[[nodiscard]] bool reveal_on_container_hover_default();
void set_reveal_on_container_hover_default(bool enabled);

[[nodiscard]] inline bool resolve_reveal_on_container_hover(ScrollbarReveal reveal) {
    if (reveal == ScrollbarReveal::OnContainerHover) return true;
    if (reveal == ScrollbarReveal::Visible) return false;
    return reveal_on_container_hover_default();
}

} // namespace scroll

// Low-level scroll behavior. Components expose this through friendly props;
// the core only uses these values during layout, hit-testing and painting.
struct ScrollOptions {
    bool enabled = false;
    ScrollbarMode mode = ScrollbarMode::Auto;
    ScrollbarSide side = ScrollbarSide::Right;
    ScrollAxis axis = ScrollAxis::Vertical;

    // Thin capsule by default. The hover width expands the bar without
    // changing the thumb position.
    float width = 4.0f;
    float hover_width = 8.0f;
    float inset = 2.0f;
    // Negative means "use the full capsule radius".
    float radius = -1.0f;
    float min_thumb = 20.0f;
    // Reserve a gutter for the bar so content never runs underneath it.
    // Set false only when an overlay scrollbar is intentional.
    bool reserve_space = true;

    // Consolas/logs: keep the viewport glued to the bottom as content grows.
    bool auto_bottom = false;

    // Transparent colors fall back to the theme.
    Color thumb_color = colors::transparent;
    Color track_color = colors::transparent;

    // Scrollbar reveal behavior. Inherit uses the app default.
    ScrollbarReveal reveal = ScrollbarReveal::Inherit;
};

} // namespace bamboo
