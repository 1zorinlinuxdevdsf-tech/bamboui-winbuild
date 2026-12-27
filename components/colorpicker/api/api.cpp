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

#include <bamboo/components/colorpicker/ColorPickerApi.hpp>
#include <bamboo/components/colorpicker/ColorPickerLogic.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace bamboo::colorpicker {

namespace {

uint8_t alpha_byte(double alpha) {
    return static_cast<uint8_t>(
        std::lround(std::clamp(alpha, 0.0, 1.0) * 255.0));
}

Color color_from_hex(std::string_view hex, double alpha = 1.0) {
    logic::Rgb rgb{};
    if (!logic::hex_to_rgb(hex, rgb)) {
        return Color{128, 128, 128, alpha_byte(alpha)};
    }
    const auto channel = [](double v) {
        return static_cast<uint8_t>(
            std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
    };
    return Color{channel(rgb.r), channel(rgb.g), channel(rgb.b), alpha_byte(alpha)};
}

// Pure hue at full saturation and value: the two ends of the saturation square
// and of every hue ramp stop.
Color hue_color(double h) {
    return color_from_hex(logic::hsv_to_hex(logic::Hsv{h, 1.0, 1.0}));
}

// Copy-to-clipboard glyph, inlined so the picker renders the same in any app.
constexpr const char* kCopySvg =
    "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
    "fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' "
    "stroke-linejoin='round'><rect x='9' y='9' width='13' height='13' rx='2'/>"
    "<path d='M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1'/></svg>";

// Deterministic checkerboard painted in fixed inner-box coordinates. The
// surface is decorative: ignore_pointer keeps the parent track draggable
// through it (both hit testing and draggable_at skip the subtree).
Element make_checker(Color a, Color b, float width, float height, int cols, int rows,
                     std::string key = {}) {
    const float w = std::max(0.0f, width);
    const float h = std::max(0.0f, height);
    Element box = div()
                      .absolute()
                      .left(0.0f)
                      .top(0.0f)
                      .w(px(w))
                      .h(px(h))
                      .ignore_pointer(true);
    if (!key.empty()) box.key(std::move(key));
    if (cols <= 0 || rows <= 0 || w <= 0.0f || h <= 0.0f) return box;
    const float tw = w / static_cast<float>(cols);
    const float th = h / static_cast<float>(rows);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            box.child(div()
                          .absolute()
                          .left(static_cast<float>(c) * tw)
                          .top(static_cast<float>(r) * th)
                          .w(px(tw + 0.5f))
                          .h(px(th + 0.5f))
                          .bg(((r + c) % 2) == 0 ? a : b)
                          .ignore_pointer(true));
        }
    }
    return box;
}

void apply_corners(Radius4& radius, const CornerRadii& corners) {
    if (corners.tl >= 0.0f) radius.tl = corners.tl;
    if (corners.tr >= 0.0f) radius.tr = corners.tr;
    if (corners.br >= 0.0f) radius.br = corners.br;
    if (corners.bl >= 0.0f) radius.bl = corners.bl;
}

// Layers resolved extended styling onto a Style. Explicit fields only
// override what was copied/built before, which lets preset_hover/active layer
// on top of the base preset style without clobbering inherited properties.
void apply_part_style(Style& s, const logic::ResolvedPartStyle& part) {
    apply_corners(s.radius, part.corners);
    if (part.has_shadow) s.shadows = part.shadows;
    if (part.border_gradient.enabled) s.border_gradient = part.border_gradient;
    if (part.has_beam) {
        s.effect.kind = EffectKind::BorderBeam;
        s.effect.border_beam = part.beam;
    }
    if (part.background_gradient.enabled) s.gradient = part.background_gradient;
    if (part.has_opacity) s.opacity = part.opacity;
    if (part.has_clip_path) s.clip_path = part.clip_path;
}

void apply_part_style(Element el, const logic::ResolvedPartStyle& part) {
    apply_part_style(el.style(), part);
}

} // namespace

Element build(Ui& ui, const ColorPickerProps& props) {
    const Theme& theme = Theme::current();
    const logic::ResolvedStyle style =
        logic::resolve_style(props.style, theme, props.compact);

    const std::string key = props.state_key.empty() ? "colorpicker" : props.state_key;
    State& state = ui.state();
    State* sp = &state;
    const std::string prop_value_key = key + ".prop_value";

    // ── Resolve the effective colour + HSV + alpha from state / props ──────
    std::string stored_hex = logic::normalize_hex(state.get_string(key, ""));
    const std::string prop_hex = logic::normalize_hex(props.value);
    const bool has_last_prop = state.has(prop_value_key);
    const std::string last_prop = state.get_string(prop_value_key, "");
    logic::Hsv hsv{};
    bool hsv_ready = false;

    // A changed value prop updates state (controlled-ish). A fixed prop keeps
    // yielding to user edits because last_prop stops changing.
    if (!prop_hex.empty() && (!has_last_prop || last_prop != prop_hex)) {
        if (stored_hex.empty() || stored_hex != prop_hex) {
            logic::hex_to_hsv(prop_hex, hsv);
            state.set_float(key + ".h", static_cast<float>(hsv.h));
            state.set_float(key + ".s", static_cast<float>(hsv.s));
            state.set_float(key + ".v", static_cast<float>(hsv.v));
            state.set_string(key, prop_hex);
            stored_hex = prop_hex;
            hsv_ready = true;
        }
        state.set_string(prop_value_key, prop_hex);
    } else if (!prop_hex.empty() && !has_last_prop) {
        state.set_string(prop_value_key, prop_hex);
    }

    if (stored_hex.empty()) {
        const std::string seed = prop_hex.empty() ? std::string("#808080") : prop_hex;
        logic::hex_to_hsv(seed, hsv);
        state.set_float(key + ".h", static_cast<float>(hsv.h));
        state.set_float(key + ".s", static_cast<float>(hsv.s));
        state.set_float(key + ".v", static_cast<float>(hsv.v));
        state.set_string(key, seed);
        stored_hex = seed;
        hsv_ready = true;
        if (!prop_hex.empty() && !state.has(prop_value_key)) {
            state.set_string(prop_value_key, prop_hex);
        }
    }

    if (!hsv_ready) {
        logic::hex_to_hsv(stored_hex, hsv);
        // Keep stored hue/saturation/value when they still produce the current
        // hex; grey/black then retain the last picker hue instead of resetting.
        if (state.has(key + ".h")) {
            logic::Hsv stored{
                state.get_float(key + ".h", static_cast<float>(hsv.h)),
                state.get_float(key + ".s", static_cast<float>(hsv.s)),
                state.get_float(key + ".v", static_cast<float>(hsv.v))};
            if (logic::hsv_to_hex(stored) == stored_hex) hsv = stored;
        }
    }

    const double alpha =
        std::clamp(static_cast<double>(state.get_float(key + ".a",
                                                       static_cast<float>(props.alpha))),
                   0.0, 1.0);
    if (!state.has(key + ".a")) state.set_float(key + ".a", static_cast<float>(alpha));

    // ── State commit helpers (always read live state, never stale captures) ─
    const auto set_hsv_state = [sp, key](logic::Hsv next) {
        next.h = logic::normalize_hue(next.h);
        next.s = std::clamp(next.s, 0.0, 1.0);
        next.v = std::clamp(next.v, 0.0, 1.0);
        const std::string hex = logic::hsv_to_hex(next);
        sp->set_float(key + ".h", static_cast<float>(next.h));
        sp->set_float(key + ".s", static_cast<float>(next.s));
        sp->set_float(key + ".v", static_cast<float>(next.v));
        sp->set_string(key, hex);
        return hex;
    };
    const auto set_hex_state = [sp, key](const std::string& value) {
        const std::string norm = logic::normalize_hex(value);
        if (norm.empty()) return false;
        const std::string prev = logic::normalize_hex(sp->get_string(key, ""));
        if (prev == norm) return true;
        logic::Hsv next{};
        logic::hex_to_hsv(norm, next);
        sp->set_float(key + ".h", static_cast<float>(next.h));
        sp->set_float(key + ".s", static_cast<float>(next.s));
        sp->set_float(key + ".v", static_cast<float>(next.v));
        sp->set_string(key, norm);
        return true;
    };
    const auto read_hsv = [sp, key]() -> logic::Hsv {
        logic::Hsv cur{};
        const std::string hex = logic::normalize_hex(sp->get_string(key, "#808080"));
        logic::hex_to_hsv(hex.empty() ? std::string_view("#808080") : std::string_view(hex),
                          cur);
        if (sp->has(key + ".h")) {
            logic::Hsv stored{
                sp->get_float(key + ".h", static_cast<float>(cur.h)),
                sp->get_float(key + ".s", static_cast<float>(cur.s)),
                sp->get_float(key + ".v", static_cast<float>(cur.v))};
            if (!hex.empty() && logic::hsv_to_hex(stored) == hex) return stored;
        }
        return cur;
    };

    const float w = static_cast<float>(std::max(props.width, props.compact ? 220 : 240));
    const float pad = style.panel_padding;
    const float gap = style.panel_gap;
    const float border_w = style.panel_border_width;
    const float content_w = std::max(0.0f, w - (pad + border_w) * 2.0f);
    const std::string hex = stored_hex;

    // ── Panel ──────────────────────────────────────────────────────────────
    Element root = div()
                       .flex_col()
                       .gap(gap)
                       .w(px(w))
                       .shrink(0.0f)
                       .p(pad)
                       .bg(style.panel_background)
                       .border(border_w,
                               border_w > 0.0f ? style.panel_border_color
                                               : colors::transparent)
                       .rounded(style.panel_radius)
                       .key(key);
    apply_part_style(root, style.panel);
    if (props.disabled) root.style().opacity *= 0.55f;

    // ── Optional preview strip ─────────────────────────────────────────────
    if (props.show_preview) {
        Element preview = div()
                              .w(pct(100.0f))
                              .h(px(style.preview_height))
                              .rounded(style.preview_radius)
                              .border(style.preview_border_width,
                                      style.preview_border_width > 0.0f
                                          ? style.preview_border_color
                                          : colors::transparent)
                              .clip()
                              .key(key + ".preview");
        apply_part_style(preview, style.preview);
        const float inner_w = std::max(0.0f, content_w - style.preview_border_width * 2.0f);
        const float inner_h = std::max(0.0f, style.preview_height - style.preview_border_width * 2.0f);
        preview.child(make_checker(style.alpha_checker_color_a, style.alpha_checker_color_b,
                                   inner_w, inner_h, 8, 2, key + ".preview_checker"));
        preview.child(div()
                          .absolute()
                          .left(0.0f)
                          .top(0.0f)
                          .size(pct(100.0f), pct(100.0f))
                          .bg(color_from_hex(hex, alpha))
                          .ignore_pointer(true)
                          .key(key + ".preview_tint"));
        root.child(preview);
    }

    // ── Saturation / value square ──────────────────────────────────────────
    if (props.show_gradient) {
        const float field_h = style.gradient_height;
        const float thumb_size = style.gradient_thumb_size;
        Element field = div()
                            .w(pct(100.0f))
                            .h(px(field_h))
                            .rounded(style.gradient_radius)
                            .key(key + ".field");
        if (style.gradient_border_width > 0.0f) {
            field.border(style.gradient_border_width, style.gradient_border_color);
        }
        if (!props.disabled) field.cursor(Cursor::Crosshair);
        apply_part_style(field, style.gradient_field);

        Element surface = div()
                              .absolute()
                              .left(0.0f)
                              .top(0.0f)
                              .size(pct(100.0f), pct(100.0f))
                              .rounded(style.gradient_radius)
                              .clip()
                              .ignore_pointer(true)
                              .key(key + ".field_surface");
        surface.style().radius = style.gradient_field.radius;
        surface.child(div()
                          .absolute()
                          .left(0.0f)
                          .top(0.0f)
                          .size(pct(100.0f), pct(100.0f))
                          .bg_gradient(hue_color(hsv.h), Color{0, 0, 0, 255}, 90.0f)
                          .ignore_pointer(true)
                          .key(key + ".field_hue"));
        surface.child(div()
                          .absolute()
                          .left(0.0f)
                          .top(0.0f)
                          .size(pct(100.0f), pct(100.0f))
                          .bg_gradient(Color{255, 255, 255, 255},
                                       Color{255, 255, 255, 0}, 0.0f)
                          .ignore_pointer(true)
                          .key(key + ".field_white"));
        field.child(surface);

        const float cx = static_cast<float>(hsv.s) * content_w;
        const float cy = static_cast<float>(1.0 - hsv.v) * field_h;
        Element thumb = div()
                            .absolute()
                            .left(cx - thumb_size * 0.5f)
                            .top(cy - thumb_size * 0.5f)
                            .w(px(thumb_size))
                            .h(px(thumb_size))
                            .rounded(style.gradient_thumb_radius)
                            .bg(style.gradient_thumb_color)
                            .border(style.gradient_thumb_border_width,
                                    style.gradient_thumb_border_color)
                            .ignore_pointer(true)
                            .key(key + ".field_thumb");
        apply_part_style(thumb, style.gradient_thumb);
        field.child(thumb);

        if (!props.disabled) {
            field.on_drag_xy([read_hsv, set_hsv_state](float x, float y) {
                logic::Hsv next = read_hsv();
                next.s = std::clamp(static_cast<double>(x), 0.0, 1.0);
                next.v = std::clamp(1.0 - static_cast<double>(y), 0.0, 1.0);
                set_hsv_state(next);
            });
        }
        root.child(field);
    }

    // ── Hue strip ──────────────────────────────────────────────────────────
    if (props.show_hue_slider) {
        const float lane_h = style.hue_height;
        const float track_h = style.hue_track_height;
        const float tw = style.hue_thumb_width;
        const float th = style.hue_thumb_height;
        Element hue = div().w(pct(100.0f)).h(px(lane_h)).key(key + ".hue");
        if (!props.disabled) hue.cursor(Cursor::Hand);

        Element track = div()
                            .absolute()
                            .left(0.0f)
                            .top((lane_h - track_h) * 0.5f)
                            .w(pct(100.0f))
                            .h(px(track_h))
                            .bg(style.hue_track_background)
                            .border(style.hue_track_border_width,
                                    style.hue_track_border_width > 0.0f
                                        ? style.hue_track_border_color
                                        : colors::transparent)
                            .rounded(style.hue_track_radius)
                            .clip()
                            .ignore_pointer(true)
                            .key(key + ".hue_track");
        apply_part_style(track, style.hue_track);
        const float inner_w =
            std::max(0.0f, content_w - style.hue_track_border_width * 2.0f);
        const float seg_w = inner_w / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const double from = static_cast<double>(i) * 60.0;
            track.child(div()
                            .absolute()
                            .left(static_cast<float>(i) * seg_w)
                            .top(0.0f)
                            .w(px(seg_w + 0.5f))
                            .h(pct(100.0f))
                            .bg_gradient(hue_color(from), hue_color(from + 60.0), 0.0f)
                            .ignore_pointer(true)
                            .key(key + ".hue_segment." + std::to_string(i)));
        }
        hue.child(track);

        const float fraction = std::clamp(hsv.h / 360.0, 0.0, 1.0);
        const float cx = static_cast<float>(fraction) * content_w;
        Element thumb = div()
                            .absolute()
                            .left(cx - tw * 0.5f)
                            .top((lane_h - th) * 0.5f)
                            .w(px(tw))
                            .h(px(th))
                            .rounded(style.hue_thumb_radius)
                            .bg(style.hue_thumb_color)
                            .border(style.hue_thumb_border_width,
                                    style.hue_thumb_border_color)
                            .ignore_pointer(true)
                            .key(key + ".hue_thumb");
        apply_part_style(thumb, style.hue_thumb);
        hue.child(thumb);

        if (!props.disabled) {
            hue.on_drag([read_hsv, set_hsv_state](float x) {
                logic::Hsv next = read_hsv();
                next.h = std::clamp(static_cast<double>(x), 0.0, 1.0) * 360.0;
                set_hsv_state(next);
            });
        }
        root.child(hue);
    }

    // ── Alpha ramp, only when the host asks for it ─────────────────────────
    if (props.show_alpha) {
        const float lane_h = style.alpha_height;
        const float track_h = style.alpha_track_height;
        const float tw = style.alpha_thumb_width;
        const float th = style.alpha_thumb_height;
        const Color solid = color_from_hex(hex);
        Color clear = solid;
        clear.a = 0;

        Element lane = div().w(pct(100.0f)).h(px(lane_h)).key(key + ".alpha");
        if (!props.disabled) lane.cursor(Cursor::Hand);

        Element track = div()
                            .absolute()
                            .left(0.0f)
                            .top((lane_h - track_h) * 0.5f)
                            .w(pct(100.0f))
                            .h(px(track_h))
                            .bg(style.alpha_track_background)
                            .border(style.alpha_track_border_width,
                                    style.alpha_track_border_width > 0.0f
                                        ? style.alpha_track_border_color
                                        : colors::transparent)
                            .rounded(style.alpha_track_radius)
                            .clip()
                            .ignore_pointer(true)
                            .key(key + ".alpha_track");
        apply_part_style(track, style.alpha_track);
        const float inner_w =
            std::max(0.0f, content_w - style.alpha_track_border_width * 2.0f);
        const float inner_h =
            std::max(0.0f, track_h - style.alpha_track_border_width * 2.0f);
        track.child(make_checker(style.alpha_checker_color_a, style.alpha_checker_color_b,
                                 inner_w, inner_h, 8, 2, key + ".alpha_checker"));
        track.child(div()
                        .absolute()
                        .left(0.0f)
                        .top(0.0f)
                        .size(pct(100.0f), pct(100.0f))
                        .bg_gradient(clear, solid, 0.0f)
                        .ignore_pointer(true)
                        .key(key + ".alpha_tint"));
        lane.child(track);

        const float cx = static_cast<float>(alpha) * content_w;
        Element thumb = div()
                            .absolute()
                            .left(cx - tw * 0.5f)
                            .top((lane_h - th) * 0.5f)
                            .w(px(tw))
                            .h(px(th))
                            .rounded(style.alpha_thumb_radius)
                            .bg(style.alpha_thumb_color)
                            .border(style.alpha_thumb_border_width,
                                    style.alpha_thumb_border_color)
                            .ignore_pointer(true)
                            .key(key + ".alpha_thumb");
        apply_part_style(thumb, style.alpha_thumb);
        lane.child(thumb);

        if (!props.disabled) {
            lane.on_drag([sp, key](float x) {
                sp->set_float(key + ".a",
                              static_cast<float>(std::clamp(x, 0.0f, 1.0f)));
            });
        }
        root.child(lane);
    }

    // ── Hex field + copy button ────────────────────────────────────────────
    Element copy_btn;
    if (props.show_copy) {
        copy_btn = div()
                       .flex()
                       .items_center()
                       .justify_center()
                       .w(px(style.copy_button_size))
                       .h(px(style.copy_button_size))
                       .shrink(0.0f)
                       .bg(style.copy_background)
                       .rounded(style.copy_radius)
                       .key(key + ".copy");
        if (style.copy_border_width > 0.0f) {
            copy_btn.border(style.copy_border_width, style.copy_border_color);
        }
        apply_part_style(copy_btn, style.copy);
        Style hover = copy_btn.style();
        hover.bg = style.copy_hover_background;
        copy_btn.hover_style(hover);
        if (!props.disabled) {
            copy_btn.cursor(Cursor::Hand);
            copy_btn.on_click([u = &ui, hex]() { u->set_clipboard_text(hex); });
        }
        Element icon = div()
                           .w(px(style.copy_icon_size))
                           .h(px(style.copy_icon_size))
                           .shrink(0.0f)
                           .ignore_pointer(true)
                           .key(key + ".copy_icon");
        icon.icon_svg(kCopySvg);
        icon.icon_tint(style.copy_icon_color);
        copy_btn.child(icon);
    }

    if (props.show_hex) {
        Element row = div()
                          .flex()
                          .items_center()
                          .gap(style.input_gap)
                          .w(pct(100.0f))
                          .h(px(style.input_height))
                          .px(style.input_padding_x)
                          .bg(style.input_background)
                          .border(style.input_border_width,
                                  style.input_border_width > 0.0f
                                      ? style.input_border_color
                                      : colors::transparent)
                          .rounded(style.input_radius)
                          .key(key + ".hex_row");
        apply_part_style(row, style.input);
        if (!props.disabled) row.cursor(Cursor::IBeam);

        Element hash = text("#");
        hash.text_size(style.input_font_size)
            .text_color(style.input_prefix_color)
            .shrink(0.0f)
            .text_selectable(false)
            .ignore_pointer(true)
            .key(key + ".hex_prefix");
        row.child(hash);

        const std::string digits = hex.size() == 7 ? hex.substr(1) : hex;
        Element value = text(digits);
        value.editable(!props.disabled)
            .edit_mirror_text()
            .text_size(style.input_font_size)
            .text_color(style.input_text_color)
            .grow(1.0f)
            .leading(1.2f)
            .line_clamp(1)
            .text_wrap(TextWrap::NoWrap)
            .key(key + ".hex")
            .on_text_change([set_hex_state](const std::string& raw) {
                std::string clean(logic::trim(raw));
                if (!clean.empty() && clean.front() == '#') clean.erase(clean.begin());
                if (clean.size() != 6) return;
                for (char& c : clean) {
                    if (logic::hex_digit(c) < 0) return;
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                set_hex_state("#" + clean);
            });
        row.child(value);
        if (props.show_copy) row.child(copy_btn);
        if (!props.disabled) {
            const std::string edit_key = key + ".hex";
            row.on_click([u = &ui, edit_key]() { u->focus_edit(edit_key); });
        }
        root.child(row);
    } else if (props.show_copy) {
        root.child(copy_btn);
    }

    // ── Swatches ───────────────────────────────────────────────────────────
    if (props.show_presets) {
        const std::vector<std::string> presets = logic::resolve_presets(props.presets);
        Element row = div()
                          .grid()
                          .gap(style.preset_gap)
                          .w(pct(100.0f))
                          .key(key + ".presets");
        if (style.preset_columns > 0) {
            row.grid_cols(style.preset_columns);
        } else {
            row.grid_auto_fill(std::max(1.0f, style.preset_swatch_size));
        }
        for (size_t i = 0; i < presets.size(); ++i) {
            const std::string& preset = presets[i];
            const bool active = preset == hex;
            Element swatch = div()
                                 .w(pct(100.0f))
                                 .h(px(style.preset_swatch_size))
                                 .bg(color_from_hex(preset))
                                 .rounded(style.preset_swatch_radius)
                                 .border(active ? style.preset_active_border_width
                                                : style.preset_border_width,
                                         active ? style.preset_active_border_color
                                                : style.preset_border_color)
                                 .key(key + ".preset." + std::to_string(i));
            apply_part_style(swatch, style.preset);
            if (active) apply_part_style(swatch, style.preset_active);
            if (!active) {
                Style hover = swatch.style();
                hover.border_color = style.preset_hover_border_color;
                apply_part_style(hover, style.preset_hover);
                swatch.hover_style(hover);
            }
            if (!props.disabled) {
                swatch.cursor(Cursor::Hand);
                swatch.on_click([set_hex_state, preset]() { set_hex_state(preset); });
            }
            row.child(swatch);
        }
        root.child(row);
    }

    return root;
}

} // namespace bamboo::colorpicker
