#pragma once
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/scroll.hpp>
#include <bamboo/ui/shadow.hpp>
#include <bamboo/ui/units.hpp>
#include <cstdint>
#include <string>

namespace bamboo {

enum class FlexDirection : uint8_t { Row, Column };
enum class FlexWrap : uint8_t { NoWrap, Wrap };
enum class Align : uint8_t { Start, Center, End, Stretch, Baseline, Auto };
enum class Justify : uint8_t { Start, Center, End, SpaceBetween, SpaceAround };
enum class PositionMode : uint8_t { Relative, Absolute };
enum class Overlap : uint8_t { Avoid, Allow };
// How a picked-up node follows the pointer. `Free` moves it with the cursor
// in both axes; the other two slide it along one axis with the grabbed point
// under the cursor, clamped to its `drag_bounds` ancestor.
enum class DragAxis : uint8_t { Free, Horizontal, Vertical };
enum class TextAlign : uint8_t { Start, Center, End };
enum class TextWrap : uint8_t { NoWrap, Wrap, Ellipsis, Balance };
enum class FontWeight : uint16_t { Regular = 400, Medium = 500, SemiBold = 600, Bold = 700 };

// Backdrop effects (components/effects). The renderer blurs what is already
// painted behind the node and blends it back with an optional vertical mask.
// Layout mode of a container. Flex is the default and keeps every existing
// tree unchanged; Block is CSS block flow (children stack, fill the width);
// Grid is the track-based layout below.
enum class Display : uint8_t { Flex, Block, Grid };
// Distribution of wrapped lines / grid rows on the cross axis.
enum class AlignContent : uint8_t { Start, Center, End, SpaceBetween, SpaceAround, Stretch };

// One grid track: a fixed size, a fraction of the leftover space, or auto
// (sized by its content).
struct GridTrack {
    enum class Unit : uint8_t { Auto, Px, Fr };
    Unit unit = Unit::Auto;
    float value = 0.0f;
};

inline constexpr int kMaxGridTracks = 12;

// Column/row template. `auto_fill > 0` expands it to
// repeat(auto-fill, minmax(auto_fill, 1fr)) against the available size.
struct GridTemplate {
    uint8_t count = 0;
    GridTrack tracks[kMaxGridTracks]{};
    float auto_fill = 0.0f;
};

constexpr GridTrack track_auto() { return {GridTrack::Unit::Auto, 0.0f}; }
constexpr GridTrack track_px(float v) { return {GridTrack::Unit::Px, v}; }
constexpr GridTrack fr(float v) { return {GridTrack::Unit::Fr, v}; }

inline GridTemplate equal_tracks(int n) {
    GridTemplate out;
    if (n < 1) n = 1;
    if (n > kMaxGridTracks) n = kMaxGridTracks;
    out.count = uint8_t(n);
    for (int i = 0; i < n; ++i) out.tracks[i] = fr(1.0f);
    return out;
}

enum class EffectKind : uint8_t { None, Blur };
struct Effect {
    EffectKind kind = EffectKind::None;
    // Gaussian standard deviation in logical px.
    float blur = 0.0f;
    // Vertical alpha mask over the node box, 0..1 of its height: opaque above
    // `mask_top`, fading linearly to transparent at `mask_bottom`. Equal
    // values disable the mask.
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;

    [[nodiscard]] bool enabled() const { return kind != EffectKind::None && blur > 0.0f; }
};

// Window-space overlays (tooltips, popups) use the top paint layer. The value
// is just the highest index the engine reserves for hosts.
inline constexpr int kOverlayIndex = 1000;

// Linear background gradient, measured in the node's own box. `from` paints at
// the start of the axis and `to` at the end; the angle is in degrees, 0 being
// left to right and 90 top to bottom. Each stop carries its own alpha, so a
// fade-out is the same path as a ramp between two hues.
struct Gradient {
    Color from = colors::transparent;
    Color to = colors::transparent;
    float angle = 0.0f;
    bool enabled = false;
};

// POD style block. ~300 bytes, lives inside Element and is copied into the
// frame arena by every mutator (write-through), so chains never allocate.
struct Style {
    // sizing
    Length width{};
    Length height{};
    Length min_w{};
    Length min_h{};
    Length max_w{};
    Length max_h{};
    Length flex_basis{};
    // CSS aspect-ratio (width / height). 0 disables it. When one axis is auto
    // and the other is definite, layout derives the missing axis from it.
    float aspect_ratio = 0.0f;

    float grow = 0.0f;
    float shrink = 1.0f;

    // spacing
    Edges padding{};
    Edges margin{};

    // flex
    FlexDirection direction = FlexDirection::Row;
    FlexWrap wrap = FlexWrap::NoWrap;
    Align align_items = Align::Stretch;
    Align align_self = Align::Auto;
    Justify justify = Justify::Start;
    float gap = 0.0f;

    // layout mode and multi-line distribution
    Display display = Display::Flex;
    AlignContent align_content = AlignContent::Start;
    // Flex/grid item order (stable: equal orders keep tree order).
    int order = 0;

    // grid
    GridTemplate grid_cols{};
    GridTemplate grid_rows{};
    // Explicit 0-based placement, -1 means auto flow.
    int grid_column = -1;
    int grid_row = -1;
    int grid_column_span = 1;
    int grid_row_span = 1;

    // position
    PositionMode position = PositionMode::Relative;
    // Relative flow children may not collide with an earlier sibling unless
    // this is explicitly opted into. Absolute placement is already intentional.
    Overlap overlap = Overlap::Avoid;
    float top = kAuto;
    float right = kAuto;
    float bottom = kAuto;
    float left = kAuto;

    // paint
    Color bg = colors::transparent;
    // Painted instead of `bg` when enabled; the border keeps its own color.
    Gradient gradient{};
    float opacity = 1.0f;
    // Paint layer. Zero follows tree order; a non-zero index paints the whole
    // subtree after the base tree in ascending order and wins hit-testing
    // against lower layers. It is an order, not a fixed list of layers.
    int index = 0;
    Radius4 radius{};
    // 0 keeps circular corners; >= 2 draws a superellipse (Discord's squircle):
    // the rect SDF uses it as the exponent of its power-norm.
    float superellipse = 0.0f;
    float border_width = 0.0f;
    Color border_color = colors::transparent;
    ShadowStack shadows{};
    // Paint-only animation transform: the renderer offsets this node and its
    // whole subtree and scales the node's own paint. Layout and hit-testing
    // ignore both, so a hover lift never reflows the page.
    float anim_offset_x = 0.0f;
    float anim_offset_y = 0.0f;
    // CSS translate() percentages resolve against the element's own box. Kept
    // separate from anim_offset because the size is only known at arrange time.
    float translate_pct_x = 0.0f;
    float translate_pct_y = 0.0f;
    float anim_scale = 1.0f;
    bool clip = false;
    // Stretches an icon over its whole box instead of fitting it preserving
    // its aspect ratio (SVG preserveAspectRatio='none').
    bool icon_stretch = false;
    Effect effect{};
    ScrollOptions scroll{};

    // text
    float font_size = 0.0f;
    FontWeight font_weight = FontWeight::Regular;
    // Named font family (empty = host default). Resolved against the font
    // registry by (family, font_weight, italic runs) at shaping time.
    std::string font_family;
    Color text_color = colors::transparent;
    float letter_spacing = 0.0f;
    float line_height = 1.3f;
    TextAlign text_align = TextAlign::Start;
    TextWrap text_wrap = TextWrap::Wrap;
    int line_clamp = 0;
    // Visual-only nudge for text inside its own box (buttons use this).
    float text_offset_x = 0.0f;
    float text_offset_y = 0.0f;
};

} // namespace bamboo
