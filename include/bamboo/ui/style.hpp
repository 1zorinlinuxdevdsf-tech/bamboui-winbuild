// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <bamboo/ui/clip_path.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/filter.hpp>
#include <bamboo/ui/paint.hpp>
#include <bamboo/ui/transform.hpp>
#include <bamboo/ui/scroll.hpp>
#include <bamboo/ui/shadow.hpp>
#include <bamboo/ui/units.hpp>
#include <cstdint>
#include <memory>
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
enum class FontWeight : uint16_t {
    Thin = 100,
    ExtraLight = 200,
    Light = 300,
    Regular = 400,
    Medium = 500,
    SemiBold = 600,
    Bold = 700,
    ExtraBold = 800,
    Black = 900
};

// Numeric weight helpers (CSS range 1..1000). A precise weight > 0 overrides
// the enum value; 0 means "use the enum". Fine weights such as 425 or 550
// interpolate between available faces, or use calibrated synthetic weight.
inline constexpr float font_weight_value(FontWeight w, float precise = 0.0f) {
    return precise > 0.0f ? precise : static_cast<float>(static_cast<uint16_t>(w));
}
inline constexpr FontWeight font_weight_from(float w) {
    if (!(w > 0.0f)) w = 400.0f;
    if (w < 1.0f) w = 1.0f;
    else if (w > 1000.0f) w = 1000.0f;
    return static_cast<FontWeight>(static_cast<uint16_t>(w + 0.5f));
}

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

enum class EffectKind : uint8_t {
    None,
    Blur,
    LiquidGlass,
    Grain,
    BorderBeam,
    Vibrancy,
    ContentFilter,
    BackdropFilter,
    // Internal renderer barriers: custom GPU surfaces (shader/canvas/scene3d)
    // and data-driven post-process effect chains. They are never stored in
    // Style::effect; the paint walk emits them as barrier ops.
    CustomSurface,
    CustomPost,
};

// Film grain + ordered dithering over the element's already painted content.
// Unlike blur/glass (which replace the backdrop *behind* the node), grain is a
// post-content pass: the node's background, children and text are captured
// after they are drawn and written back with noise, so it can dither a
// gradient or texture the whole surface. It respects the node's rounded
// corners and clip. The capture is the shared backdrop service, so the region
// is bounded to 2048x2048 device px like the other backdrop effects.
struct Grain {
    // Noise amplitude, 0..1 (0.06 is a light film grain).
    float intensity = 0.06f;
    // Noise cell size in logical px (1 = one cell per logical pixel).
    float scale = 1.0f;
    // 0 = off. Above 0, ordered 4x4 Bayer dithering is applied before
    // quantizing to fewer colour levels: this is what removes banding from
    // smooth gradients without making the grain look like random static.
    float dither = 0.0f;
    // Noise animation in cycles per second (0 = still). The host repaints
    // while a speed above 0 is on screen.
    float speed = 0.0f;
};

// Field-by-field mix, for hover transitions.
Grain mix(const Grain& a, const Grain& b, float t);
BorderGradient mix(const BorderGradient& a, const BorderGradient& b, float t);

// Animated border: a conic gradient along the node's outline, with an
// optional bright arc travelling around it and a soft outer glow. Like grain
// it is a post-content pass (it draws over the node's own pixels), but unlike
// grain it does not capture the backdrop: the border and glow are additive
// geometry, so it is cheap and works on any element. Colors left transparent
// resolve from the theme (primary -> a lighter primary) in the paint walk.
struct BorderBeam {
    // Thickness of the ring in logical px. 0 with glow 0 disables the effect.
    float width = 1.5f;
    // Falloff radius of the outer glow in logical px (0 = no glow).
    float glow = 8.0f;
    // Alpha multiplier of the glow.
    float glow_strength = 0.5f;
    // Beam travel in turns per second (0 = still).
    float speed = 0.35f;
    // Base rotation in degrees.
    float angle = 0.0f;
    // Width of the bright arc in radians (0.05 = a thin streak, 1.5 = broad).
    float softness = 0.35f;
    // 0 = only the smooth conic gradient, 1 = the bright travelling arc.
    float beam = 0.8f;
    // Gradient stops. Transparent = automatic from the theme.
    Color from = colors::transparent;
    Color to = colors::transparent;
};

BorderBeam mix(const BorderBeam& a, const BorderBeam& b, float t);

// Vibrancy / material: the backdrop blur plus a colour grade and a tint, the
// way iOS materials and Windows Acrylic/Mica read. Saturation above 1 is what
// makes the blurred colour behind a panel feel alive instead of grey.
struct Vibrancy {
    // 1 = unchanged; 1.6-2.0 is the iOS material look.
    float saturation = 1.8f;
    // Multiplicative-ish brightness offset: 1 = unchanged.
    float brightness = 1.0f;
    // Contrast around 0.5: 1 = unchanged.
    float contrast = 1.0f;
    // Tint colour. Transparent = no tint.
    Color tint = colors::transparent;
    // How much the tint covers the graded backdrop (0..1).
    float tint_opacity = 0.0f;
};

Vibrancy mix(const Vibrancy& a, const Vibrancy& b, float t);

struct Effect {
    EffectKind kind = EffectKind::None;
    // Gaussian standard deviation in logical px (blur kind, or the glass frost).
    float blur = 0.0f;
    // Vertical alpha mask over the node box, 0..1 of its height: opaque above
    // `mask_top`, fading linearly to transparent at `mask_bottom`. Equal
    // values disable the mask.
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;
    LiquidGlass glass{};
    Grain grain{};
    BorderBeam border_beam{};
    Vibrancy vibrancy{};
    // Data-driven post-process chain (shaders/effects/<id>/effect.json):
    // applied to the node's own painted content after children, like grain.
    // post_params packs the resolved uniform block (8 vec4 slots).
    std::string post_effect_id{};
    float post_params[32]{};

    [[nodiscard]] bool enabled() const {
        if (kind == EffectKind::CustomPost) return !post_effect_id.empty();
        if (kind == EffectKind::LiquidGlass) return true;
        if (kind == EffectKind::Grain) {
            return grain.intensity > 0.0f || grain.dither > 0.0f;
        }
        if (kind == EffectKind::BorderBeam) {
            return border_beam.width > 0.0f || border_beam.glow > 0.0f;
        }
        if (kind == EffectKind::Vibrancy) return blur > 0.0f;
        return kind == EffectKind::Blur && blur > 0.0f;
    }
};

// Mix of two effects for a hover transition. Same kind: every number
// interpolates. Different kinds: the target's kind takes over at the halfway
// point (a backdrop pass cannot be half one effect and half another), with
// its numbers ramping from the source's where they share a meaning.
Effect mix(const Effect& a, const Effect& b, float t);

// Window-space overlays (tooltips, popups) use the top paint layer. The value
// is just the highest index the engine reserves for hosts.
inline constexpr int kOverlayIndex = 1000;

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
    // CSS flex-shrink: every flex item participates with its weight (default 1)
    // when the container overflows, except inside scroll containers (which keep
    // their natural content size). shrink(0) opts out explicitly.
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
    // CSS row-gap / column-gap overrides. Negative means "use gap".
    float row_gap = -1.0f;
    float column_gap = -1.0f;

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
    // Optional extended text-gradient stop list (up to 16 stops, linear only).
    // When set, the renderer's text pipeline samples these stops while the
    // angle/axis still come from `gradient`.
    std::shared_ptr<const TextGradientStops> text_gradient_stops{};
    // When true on a Text node, the text glyphs itself is filled by `gradient`
    // (CSS background-clip:text behavior) instead of `text_color`.
    bool text_gradient = false;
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
    // Optional progressive border paint. When enabled it replaces border_color
    // with an RGBA gradient along the border ring (hue + opacity/transparency).
    BorderGradient border_gradient{};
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
    // Paint-only CSS transform components. translate percent resolves against
    // this node's own box at paint time (unlike translate_pct, which shifts
    // the layout box); scale_x/scale_y multiply anim_scale around the centre.
    float anim_scale_x = 1.0f;
    float anim_scale_y = 1.0f;
    float anim_translate_pct_x = 0.0f;
    float anim_translate_pct_y = 0.0f;
    // Rotation and skew are kept as sampled CSS state. The instanced rect and
    // glyph pipelines are axis-aligned, so the renderer does not paint them;
    // components can read these fields (see docs/en/guides/css-animations.md).
    float anim_rotate_deg = 0.0f;
    float anim_skew_x_deg = 0.0f;
    float anim_skew_y_deg = 0.0f;
    // CSS 3D transform state. The 2D fast path only reads the fields above;
    // the renderer projects these with a Mat4 when any of them is non-neutral.
    float anim_translate_z = 0.0f;
    float anim_scale_z = 1.0f;
    float anim_rotate_x_deg = 0.0f;
    float anim_rotate_y_deg = 0.0f;
    // transform: perspective(Npx) or the parent property perspective: Npx.
    float anim_perspective_px = 0.0f;
    float perspective = 0.0f;
    // Arbitrary 4x4 sampled transform (matrix3d / mixed 3D lists). When
    // transform_matrix_valid is set the renderer uses this matrix instead of
    // rebuilding one from the canonical fields above.
    Mat4 transform_matrix{};
    bool transform_matrix_valid = false;
    // CSS filter chains and clip-path applied by the renderer as post passes /
    // SDF masking. Empty / None means no cost.
    FilterList filter{};
    FilterList backdrop_filter{};
    ClipPath clip_path{};
    bool clip = false;
    // Stretches an icon over its whole box instead of fitting it preserving
    // its aspect ratio (SVG preserveAspectRatio='none').
    bool icon_stretch = false;
    Effect effect{};
    ScrollOptions scroll{};

    // text
    float font_size = 0.0f;
    FontWeight font_weight = FontWeight::Regular;
    // Precise numeric weight (CSS 1..1000, e.g. 425, 500, 550, 600).
    // 0 = use font_weight. Set with Element::font_weight_num()/font_weight(float).
    float font_weight_num = 0.0f;
    // Named font family (empty = host default). Resolved against the font
    // registry by (family, font_weight, italic runs) at shaping time.
    std::string font_family;
    Color text_color = colors::transparent;
    float letter_spacing = 0.0f;
    float line_height = 1.3f;
    // > 0 lays text out on a fixed character grid of this width (see
    // txt::TextProps::cell_width). Terminals set it to the mono advance.
    float cell_width = 0.0f;
    TextAlign text_align = TextAlign::Start;
    TextWrap text_wrap = TextWrap::Wrap;
    int line_clamp = 0;
    // Visual-only nudge for text inside its own box (buttons use this).
    float text_offset_x = 0.0f;
    float text_offset_y = 0.0f;
};

} // namespace bamboo
