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

enum class EffectKind : uint8_t { None, Blur, LiquidGlass, Grain, BorderBeam, Vibrancy };

// Liquid-glass optics: the single-lens path of bilalgursen/liquid-glass (MIT).
// Like the reference, every glass is 120 design units tall whatever its size,
// so a button and a panel bend, shade and light in proportion. The backdrop
// already painted behind the node is magnified, bent inwards at the rim and
// split into colours there, covered by the tint, shaded inside the rim, lit
// along it, and the rim mirrors what surrounds the glass.
struct LiquidGlass {
    // x the reference's rim bend (44 design units). 0 disables the bend.
    float refraction = 1.0f;
    // Magnification of the middle (0 = none).
    float magnify = 0.0f;
    // Colour split at the rim.
    float dispersion = 0.12f;
    // How sharply the bend falls off from the rim inwards.
    float bend_curve = 1.6f;
    // Bevel width in logical px; 0 = the reference's (0.42 x the height,
    // kept within a square corner).
    float bevel = 0.0f;
    // Frost: gaussian blur in logical px, like CSS blur() (0 = sharp glass).
    float blur = 0.0f;
    // How much the tint covers what shows through (0 = invisible, 1 = solid).
    float tint = 0.6f;
    // Tint colour. Transparent = the reference's: white on a light page,
    // black on a dark one.
    Color tint_color = colors::transparent;
    // Saturation of what shows through (1 = unchanged).
    float saturation = 1.0f;
    // x the rim light (and what the rim mirrors), x the fresnel glow.
    float rim = 1.0f;
    float fresnel = 1.0f;
    // Light on the glass, all of it.
    float light = 1.0f;
    // Direction the rim light leans to, in degrees (270 = up, the reference's
    // light without a cursor).
    float light_angle = 270.0f;
    // The rim light leans towards the pointer while it is near (the
    // reference's cursorLight). Needs repaints on pointer motion, which the
    // host schedules only while such glass is on screen.
    bool cursor_light = true;
    // x what the rim mirrors of the surroundings (0 = nothing).
    float mirror = 1.0f;
    // x the drop shadow under the glass (0 = none, as a card whose shadow is
    // its own Style::shadow).
    float shadow = 1.0f;
};

// Mix of two glasses, field by field: what a hover transition paints.
LiquidGlass mix(const LiquidGlass& a, const LiquidGlass& b, float t);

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

    [[nodiscard]] bool enabled() const {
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
