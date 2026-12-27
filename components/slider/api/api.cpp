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

#include <bamboo/components/slider/SliderApi.hpp>

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/slider/SliderLogic.hpp>
#include <bamboo/components/slider/SliderSyntax.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/state.hpp>
#include <bamboo/ui/theme.hpp>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::slider {

namespace {

// ── Keys (stable identity for focus, pointer capture and theming) ───────────

bool frame_has_key(std::string_view key) {
    const Frame& frame = detail::frame();
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        if (frame.node(id).key == key) return true;
    }
    return false;
}

std::string choose_node_key(const SliderProps& props) {
    if (!props.key.empty()) return props.key;
    const std::string base = props.state_key.empty() ? std::string("slider") : props.state_key;
    if (!frame_has_key(base)) return base;
    for (int i = 1; i < 10000; ++i) {
        std::string candidate = base + "." + std::to_string(i);
        if (!frame_has_key(candidate)) return candidate;
    }
    return base + ".dup";
}

// ── Callbacks / state context ───────────────────────────────────────────────

struct Callbacks {
    bool range = false;
    std::function<void(float)> change{};
    std::function<void(float)> start{};
    std::function<void(float)> end{};
    std::function<void(float)> commit{};
    std::function<void(float, float)> range_change{};
    std::function<void(float, float)> range_start{};
    std::function<void(float, float)> range_end{};
    std::function<void(float, float)> range_commit{};

    void emit_start(float low, float high) const {
        if (range) {
            if (range_start) range_start(low, high);
            else if (start) start(low);
        } else if (start) {
            start(low);
        }
    }
    void emit_change(float low, float high) const {
        if (range) {
            if (range_change) range_change(low, high);
            else if (change) change(low);
        } else if (change) {
            change(low);
        }
    }
    void emit_end(float low, float high) const {
        if (range) {
            if (range_end) range_end(low, high);
            else if (end) end(low);
        } else if (end) {
            end(low);
        }
    }
    void emit_commit(float low, float high) const {
        if (range) {
            if (range_commit) range_commit(low, high);
            else if (commit) commit(low);
        } else if (commit) {
            commit(low);
        }
    }
};

struct RuntimeValues {
    float lower = 0.0f;
    float upper = 0.0f;
    int active = 0;
    float grab = 0.0f;
    bool dragging = false;
};

struct SliderContext {
    Ui* ui = nullptr;
    State* state = nullptr;
    std::string node_key{};
    std::string value_key{};
    float fallback_lower = 0.0f;
    float fallback_upper = 0.0f;
    bool is_range = false;
    std::shared_ptr<RuntimeValues> local = std::make_shared<RuntimeValues>();

    float read_lower() const {
        if (state) return state->get_float(value_key, fallback_lower);
        return local->lower;
    }
    float read_upper() const {
        if (!is_range) return read_lower();
        if (state) return state->get_float(value_key + ".upper", fallback_upper);
        return local->upper;
    }
    logic::SliderRange read_range() const { return {read_lower(), read_upper()}; }
    void write_range(logic::SliderRange r) {
        if (state) {
            if (state->get_float(value_key, r.lower) != r.lower) {
                state->set_float(value_key, r.lower);
            }
            if (is_range && state->get_float(value_key + ".upper", r.upper) != r.upper) {
                state->set_float(value_key + ".upper", r.upper);
            }
        } else {
            local->lower = r.lower;
            local->upper = r.upper;
        }
    }
    int active() const {
        if (state) return state->get_int(node_key + ".active", 0);
        return local->active;
    }
    void set_active(int next) {
        if (state) {
            if (state->get_int(node_key + ".active", -999) != next) {
                state->set_int(node_key + ".active", next);
            }
        } else {
            local->active = next;
        }
    }
    float grab() const {
        if (state) return state->get_float(node_key + ".grab", 0.0f);
        return local->grab;
    }
    void set_grab(float value) {
        if (state) {
            if (state->get_float(node_key + ".grab", -12345.0f) != value) {
                state->set_float(node_key + ".grab", value);
            }
        } else {
            local->grab = value;
        }
    }
    bool dragging() const {
        if (state) return state->get_bool(node_key + ".dragging", false);
        return local->dragging;
    }
    void set_dragging(bool value) {
        if (state) {
            if (state->get_bool(node_key + ".dragging", !value) != value) {
                state->set_bool(node_key + ".dragging", value);
            }
        } else {
            local->dragging = value;
        }
    }
};

struct SliderGeometry {
    bool vertical = false;
    float control_x = 0.0f;
    float control_y = 0.0f;
    float control_w = 0.0f;
    float control_h = 0.0f;
    float root_w = 0.0f;
    float root_h = 0.0f;
    float inset = 0.0f;  // half thumb along the travel axis
    float travel = 0.0f; // travel between thumb centres along the axis
    float track_thickness = 0.0f;
};

bool same_range(const logic::SliderRange& a, const logic::SliderRange& b, bool range) {
    if (a.lower != b.lower) return false;
    return !range || a.upper == b.upper;
}

struct Interaction {
    std::shared_ptr<SliderContext> ctx{};
    std::shared_ptr<const SliderProps> cfg{};
    Callbacks cb{};
    SliderGeometry geom{};

    float adjusted_normalized(float normalized) const {
        normalized = std::clamp(normalized, 0.0f, 1.0f);
        if (!geom.vertical) return normalized;
        const float local_y = (1.0f - normalized) * std::max(1.0f, geom.root_h);
        const float control_y = local_y - geom.control_y;
        const float control_norm =
            1.0f - (geom.control_h > 0.0f ? control_y / geom.control_h : 0.0f);
        return std::clamp(control_norm, 0.0f, 1.0f);
    }
    float pointer_fraction_at(float normalized) const {
        return logic::pointer_fraction(*cfg, adjusted_normalized(normalized));
    }

    void begin(float normalized) {
        const logic::SliderRange cur = ctx->read_range();
        const float f = pointer_fraction_at(normalized);
        const float f0 = logic::fraction_of(*cfg, cur.lower);
        const float f1 = cfg->range ? logic::fraction_of(*cfg, cur.upper) : f0;
        const float travel = std::max(1.0f, geom.travel);
        const float hit_radius = cfg->thumb_size * 0.5f + 2.0f;
        int pick = 0;
        float grab = 0.0f;
        if (cfg->range) {
            const float d0 = std::fabs(f - f0) * travel;
            const float d1 = std::fabs(f - f1) * travel;
            const bool hit0 = d0 <= hit_radius;
            const bool hit1 = d1 <= hit_radius;
            if (hit0 && hit1) pick = (d0 <= d1) ? 0 : 1;
            else if (hit0) pick = 0;
            else if (hit1) pick = 1;
            else pick = (d0 <= d1) ? 0 : 1;
            const float fpick = pick == 0 ? f0 : f1;
            const bool grabbed = pick == 0 ? hit0 : hit1;
            grab = grabbed ? (fpick - f) : 0.0f;
        } else {
            const float d0 = std::fabs(f - f0) * travel;
            const bool grabbed = d0 <= hit_radius;
            pick = 0;
            grab = grabbed ? (f0 - f) : 0.0f;
        }
        ctx->set_active(std::clamp(pick, 0, cfg->range ? 1 : 0));
        ctx->set_grab(grab);
        ctx->set_dragging(true);
        cb.emit_start(cur.lower, cur.upper);
    }

    void apply(float normalized, bool emit_change) {
        const logic::SliderRange cur = ctx->read_range();
        const float f = std::clamp(pointer_fraction_at(normalized) + ctx->grab(), 0.0f, 1.0f);
        const float requested = cfg->min + f * (cfg->max - cfg->min);
        const float snapped = logic::snap_value(*cfg, requested);
        logic::SliderRange next = cur;
        if (cfg->range) {
            const int pick = ctx->active() == 0 ? 0 : 1;
            next = pick == 0 ? logic::set_range_lower(*cfg, cur, snapped)
                             : logic::set_range_upper(*cfg, cur, snapped);
        } else {
            next.lower = snapped;
            next.upper = cur.upper;
        }
        if (!same_range(cur, next, cfg->range)) {
            ctx->write_range(next);
            if (emit_change) cb.emit_change(next.lower, next.upper);
        }
    }

    void finish() {
        const logic::SliderRange cur = ctx->read_range();
        ctx->set_dragging(false);
        ctx->set_grab(0.0f);
        cb.emit_end(cur.lower, cur.upper);
        cb.emit_commit(cur.lower, cur.upper);
    }

    void drag_begin(float normalized) { begin(normalized); }
    void drag_step(float normalized) {
        if (ctx->dragging()) {
            apply(normalized, true);
        } else {
            // Standalone dispatch_drag (tests/legacy callers): one-shot gesture.
            begin(normalized);
            apply(normalized, true);
            finish();
        }
    }
    void drag_end(float normalized) {
        if (!ctx->dragging()) return;
        apply(normalized, true);
        finish();
    }

    bool commit_changed(logic::SliderRange cur, logic::SliderRange next) {
        if (same_range(cur, next, cfg->range)) return false;
        cb.emit_start(cur.lower, cur.upper);
        ctx->write_range(next);
        cb.emit_change(next.lower, next.upper);
        cb.emit_end(next.lower, next.upper);
        cb.emit_commit(next.lower, next.upper);
        return true;
    }

    bool wheel(float dx, float dy) {
        if (cfg->disabled) return false;
        const float delta = dy != 0.0f ? dy : dx;
        if (delta == 0.0f) return true;
        const int dir = delta > 0.0f ? 1 : -1;
        const logic::SliderRange cur = ctx->read_range();
        const int pick = cfg->range ? (ctx->active() == 0 ? 0 : 1) : 0;
        const float current = pick == 0 ? cur.lower : cur.upper;
        float requested = current;
        if (cfg->step > 0.0f && cfg->wheel_step <= 0.0f) {
            requested = logic::step_value(*cfg, current, dir);
        } else {
            const float amount = cfg->wheel_step > 0.0f
                                     ? cfg->wheel_step
                                     : (cfg->step > 0.0f ? cfg->step
                                                         : (cfg->max - cfg->min) / 100.0f);
            requested = current + static_cast<float>(dir) * amount;
        }
        logic::SliderRange next = cur;
        if (cfg->range) {
            next = pick == 0 ? logic::set_range_lower(*cfg, cur, requested)
                             : logic::set_range_upper(*cfg, cur, requested);
        } else {
            next.lower = logic::snap_value(*cfg, requested);
        }
        commit_changed(cur, next);
        return true;
    }

    bool key(int key_code, int action, int mods) {
        if (cfg->disabled) return false;
        if (action != GLFW_PRESS && action != GLFW_REPEAT) return false;
        if (cfg->range && key_code == GLFW_KEY_TAB) {
            ctx->set_active(ctx->active() == 0 ? 1 : 0);
            return true;
        }
        const bool shift = (mods & GLFW_MOD_SHIFT) != 0;
        const bool inc = key_code == GLFW_KEY_RIGHT || key_code == GLFW_KEY_UP;
        const bool dec = key_code == GLFW_KEY_LEFT || key_code == GLFW_KEY_DOWN;
        const bool page_up = key_code == GLFW_KEY_PAGE_UP;
        const bool page_down = key_code == GLFW_KEY_PAGE_DOWN;
        const bool home = key_code == GLFW_KEY_HOME;
        const bool end = key_code == GLFW_KEY_END;
        if (!(inc || dec || page_up || page_down || home || end)) return false;
        const logic::SliderRange cur = ctx->read_range();
        const int pick = cfg->range ? (ctx->active() == 0 ? 0 : 1) : 0;
        const float current = pick == 0 ? cur.lower : cur.upper;
        const float range = cfg->max - cfg->min;
        float requested = current;
        if (inc || dec) {
            const int dir = inc ? 1 : -1;
            const int units = dir * (shift ? 10 : 1);
            if (cfg->step > 0.0f) {
                requested = logic::step_value(*cfg, current, units);
            } else {
                requested = current + static_cast<float>(units) * (range / 100.0f);
            }
        } else if (page_up || page_down) {
            const int dir = page_up ? 1 : -1;
            const float pstep = cfg->page_step > 0.0f
                                    ? cfg->page_step
                                    : (cfg->step > 0.0f ? cfg->step * 10.0f
                                                        : range * 0.1f);
            if (cfg->step > 0.0f) {
                const int units = std::max(1, static_cast<int>(std::lround(pstep / cfg->step)));
                requested = logic::step_value(*cfg, current, units * dir);
            } else {
                requested = current + static_cast<float>(dir) * pstep;
            }
        } else if (home) {
            requested = cfg->min;
        } else if (end) {
            requested = cfg->max;
        }
        logic::SliderRange next = cur;
        if (cfg->range) {
            next = pick == 0 ? logic::set_range_lower(*cfg, cur, requested)
                             : logic::set_range_upper(*cfg, cur, requested);
        } else {
            next.lower = logic::snap_value(*cfg, requested);
        }
        commit_changed(cur, next);
        return true;
    }

    void double_click() {
        if (cfg->disabled) return;
        const logic::SliderRange cur = ctx->read_range();
        logic::SliderRange next = cur;
        if (cfg->range) {
            next = logic::reset_range(*cfg);
        } else {
            next.lower = logic::reset_value(*cfg);
        }
        commit_changed(cur, next);
    }
};

void seed_state(State& state, const SliderProps& values, const std::string& node_key,
                const std::string& state_key) {
    const std::string prop_low_key = node_key + ".prop_value";
    const std::string prop_high_key = node_key + ".prop_upper";
    const float prop_low = values.value;
    const float prop_high = values.range ? values.upper_value : values.value;

    const auto sync = [&](const std::string& value_key, const std::string& prop_key,
                          float prop_value) {
        const bool has_value = state.has(value_key);
        const bool has_last = state.has(prop_key);
        const float last = state.get_float(prop_key, prop_value);
        if (!has_value || !has_last || last != prop_value) {
            if (!has_value || last != prop_value) state.set_float(value_key, prop_value);
            state.set_float(prop_key, prop_value);
        }
    };
    sync(state_key, prop_low_key, prop_low);
    if (values.range) sync(state_key + ".upper", prop_high_key, prop_high);

    float low = state.get_float(state_key, prop_low);
    float high = values.range ? state.get_float(state_key + ".upper", prop_high) : prop_high;
    if (values.range) {
        const logic::SliderRange norm = logic::normalize_range(values, low, high);
        if (norm.lower != low) state.set_float(state_key, norm.lower);
        if (norm.upper != high) state.set_float(state_key + ".upper", norm.upper);
    } else {
        const float clamped = logic::clamp_value(values, low);
        if (clamped != low) state.set_float(state_key, clamped);
    }

    const std::string active_key = node_key + ".active";
    if (!state.has(active_key)) state.set_int(active_key, 0);
    else {
        const int clamped = std::clamp(state.get_int(active_key, 0), 0, values.range ? 1 : 0);
        if (clamped != state.get_int(active_key, 0)) state.set_int(active_key, clamped);
    }
    const std::string dragging_key = node_key + ".dragging";
    if (!state.has(dragging_key)) state.set_bool(dragging_key, false);
    const std::string grab_key = node_key + ".grab";
    if (!state.has(grab_key)) state.set_float(grab_key, 0.0f);
}

// ── Styling helpers ─────────────────────────────────────────────────────────

struct StateFlags {
    bool disabled = false;
    bool pressed = false;
    bool focused = false;
};

void style_element(Element& el, const logic::ResolvedPartStyle& part,
                   const StateFlags& flags) {
    Style& base = el.style();
    syntax::apply_paint(base, part.base);
    if (flags.disabled) {
        syntax::apply_paint(base, part.disabled);
    } else {
        if (flags.focused) syntax::apply_paint(base, part.focus);
        if (flags.pressed) syntax::apply_paint(base, part.press);
    }
    if (!flags.disabled && (part.hover.any() || (flags.pressed && part.press.any()))) {
        Style hover = base;
        if (part.hover.any()) syntax::apply_paint(hover, part.hover);
        if (flags.pressed && part.press.any()) syntax::apply_paint(hover, part.press);
        el.hover_style(hover);
    }
}

float visual_axis_from_fraction(const SliderProps& values, float f) {
    const bool vertical = values.orientation == SliderOrientation::Vertical;
    const bool horiz_flip = values.inverted != values.rtl;
    const float p = vertical ? (values.inverted ? f : 1.0f - f)
                             : (horiz_flip ? 1.0f - f : f);
    const float size = std::max(1.0f, vertical ? values.height : values.width);
    const float inset = std::min(values.thumb_size * 0.5f, size * 0.5f);
    const float travel = std::max(0.0f, size - 2.0f * inset);
    return std::clamp((inset + p * travel) / size, 0.0f, 1.0f);
}

struct ThumbBox {
    float x = 0.0f;
    float y = 0.0f;
    float size = 0.0f;
};

ThumbBox thumb_box(const SliderProps& values, const SliderGeometry& geom, float axis) {
    ThumbBox box;
    box.size = values.thumb_size;
    if (geom.vertical) {
        const float cx = geom.control_x + geom.control_w * 0.5f;
        const float cy = geom.control_y + std::clamp(axis, 0.0f, 1.0f) * geom.control_h;
        box.x = std::clamp(cx - box.size * 0.5f, geom.control_x,
                           geom.control_x + std::max(0.0f, geom.control_w - box.size));
        box.y = std::clamp(cy - box.size * 0.5f, geom.control_y,
                           geom.control_y + std::max(0.0f, geom.control_h - box.size));
    } else {
        const float cx = geom.control_x + std::clamp(axis, 0.0f, 1.0f) * geom.control_w;
        const float cy = geom.control_y + geom.control_h * 0.5f;
        box.x = std::clamp(cx - box.size * 0.5f, geom.control_x,
                           geom.control_x + std::max(0.0f, geom.control_w - box.size));
        box.y = std::clamp(cy - box.size * 0.5f, geom.control_y,
                           geom.control_y + std::max(0.0f, geom.control_h - box.size));
    }
    return box;
}

Element build_slider_impl(const SliderProps& input_props, Ui* ui) {
    const SliderProps values = logic::resolve(input_props);
    const bool disabled = values.disabled;
    const bool vertical = values.orientation == SliderOrientation::Vertical;
    const bool range = values.range;
    const Theme& theme = Theme::current();
    const logic::ResolvedStyle style =
        logic::resolve_style(values.style, theme, values.compact, values.track_height,
                             values.thumb_size, values.shape, values.radius);

    const std::string node_key = choose_node_key(values);
    const std::string state_key = values.state_key.empty() ? "slider" : values.state_key;

    auto ctx = std::make_shared<SliderContext>();
    ctx->ui = ui;
    ctx->state = ui ? &ui->state() : nullptr;
    ctx->node_key = node_key;
    ctx->value_key = state_key;
    ctx->fallback_lower = values.value;
    ctx->fallback_upper = range ? values.upper_value : values.value;
    ctx->is_range = range;
    ctx->local->lower = values.value;
    ctx->local->upper = range ? values.upper_value : values.value;
    if (ui) seed_state(ui->state(), values, node_key, state_key);

    // Current values (state-backed when Ui is present).
    logic::SliderRange current = ctx->read_range();
    if (!range) current.upper = current.lower;
    // Keep local fallbacks in sync with the just-seeded values.
    if (!ui) {
        ctx->local->lower = values.value;
        ctx->local->upper = range ? values.upper_value : values.value;
        current = ctx->read_range();
        if (!range) current.upper = current.lower;
    }

    const bool pressed = !disabled && ctx->dragging();
    const int active_index = range ? std::clamp(ctx->active(), 0, 1) : 0;
    const auto surface_focused = [&](const std::string& key) {
        return !disabled && ui && ui->surface_focused(key);
    };
    const bool root_focused = surface_focused(node_key);
    const bool thumb0_specific = surface_focused(node_key + ".thumb");
    const bool thumb1_specific = range && surface_focused(node_key + ".thumb_upper");
    const bool thumb0_focused = thumb0_specific || (root_focused && active_index == 0);
    const bool thumb1_focused = thumb1_specific || (root_focused && active_index == 1);
    const bool any_focused = root_focused || thumb0_specific || thumb1_specific;
    auto flags_for_thumb = [&](int index) {
        StateFlags f;
        f.disabled = disabled;
        f.focused = index < 0 ? any_focused
                              : (index == 0 ? thumb0_focused : thumb1_focused);
        f.pressed = pressed && (index < 0 || index == active_index);
        return f;
    };
    const auto flags_for = [&](bool is_active_thumb) {
        StateFlags f;
        f.disabled = disabled;
        f.focused = any_focused && (!range || is_active_thumb);
        f.pressed = pressed && (!range || is_active_thumb);
        return f;
    };

    // ── Layout geometry (labels, ticks, bubble reserve) ─────────────────────
    const float control_w = values.width;
    const float control_h = values.height;
    const bool has_label = !values.label.empty();
    const bool has_desc = !values.description.empty();
    const bool has_value_readout = values.show_value;
    const bool has_bubble = values.show_value_bubble;
    const std::vector<SliderTick> tick_marks = logic::resolve_ticks(values);
    const bool has_ticks = !tick_marks.empty();
    bool any_tick_label = false;
    if (has_ticks) {
        for (const SliderTick& tick : tick_marks) {
            if (!tick.label.empty() || values.show_tick_labels) {
                any_tick_label = true;
                break;
            }
        }
    }
    const float label_line_h = style.label_font_size * 1.25f;
    const float value_line_h = style.value_font_size * 1.25f;
    const float top_row_h =
        (has_label || has_value_readout)
            ? std::max(has_label ? label_line_h : 0.0f,
                       has_value_readout ? value_line_h : 0.0f) +
                  style.label_gap
            : 0.0f;
    const float bubble_h =
        has_bubble ? style.bubble_font_size * 1.25f + 2.0f * style.bubble_padding_y +
                         2.0f * style.bubble_border_width
                   : 0.0f;
    const float bubble_reserve = has_bubble ? bubble_h + style.bubble_gap : 0.0f;
    const float control_x = 0.0f;
    const float control_y = top_row_h + bubble_reserve;

    float tick_area_h = 0.0f;
    float tick_area_w = 0.0f;
    float tick_label_w = 0.0f;
    if (has_ticks) {
        if (vertical) {
            if (any_tick_label) {
                for (const SliderTick& tick : tick_marks) {
                    const std::string text = logic::format_tick_label(values, tick);
                    tick_label_w = std::max(tick_label_w,
                                            measure_text_width(text, style.tick_label_font_size));
                }
                tick_label_w += style.tick_label_gap;
            }
            tick_area_w = style.tick_gap + style.tick_length + tick_label_w;
        } else {
            const float label_h =
                any_tick_label
                    ? style.tick_label_font_size * 1.25f + style.tick_label_gap
                    : 0.0f;
            tick_area_h = style.tick_gap + style.tick_length + label_h;
        }
    }
    const float desc_h = has_desc ? style.description_font_size * 1.25f : 0.0f;
    const float bottom_after_control =
        tick_area_h + (has_desc ? style.description_gap + desc_h : 0.0f);
    const float total_w = control_w + (vertical ? tick_area_w : 0.0f);
    const float total_h = control_y + control_h + bottom_after_control;

    SliderGeometry geom;
    geom.vertical = vertical;
    geom.control_x = control_x;
    geom.control_y = control_y;
    geom.control_w = control_w;
    geom.control_h = control_h;
    geom.root_w = total_w;
    geom.root_h = total_h;
    geom.inset = std::min(values.thumb_size * 0.5f,
                          std::min(control_w, control_h) * 0.5f);
    // Travel follows the orientation's main size, matching visual_fraction.
    const float axis_size = vertical ? control_h : control_w;
    geom.inset = std::min(values.thumb_size * 0.5f, axis_size * 0.5f);
    geom.travel = std::max(0.0f, axis_size - 2.0f * geom.inset);
    geom.track_thickness = values.track_height;

    // ── Root ────────────────────────────────────────────────────────────────
    Element root = div();
    syntax::apply_layout(root, total_w, total_h, 1.0f);
    root.key(node_key)
        .cursor(disabled ? Cursor::Arrow : Cursor::Hand);
    style_element(root, style.root, flags_for(true));
    if (disabled) root.style().opacity *= style.disabled_opacity;

    // ── Track and fill geometry ────────────────────────────────────────────
    const float track_x =
        vertical ? control_x + (control_w - values.track_height) * 0.5f
                 : control_x + geom.inset;
    const float track_y =
        vertical ? control_y + geom.inset
                 : control_y + (control_h - values.track_height) * 0.5f;
    const float track_w = vertical ? values.track_height : geom.travel;
    const float track_h = vertical ? geom.travel : values.track_height;

    auto track_fraction_of = [&](float value) {
        const float axis = logic::visual_fraction(values, value);
        if (vertical) {
            const float px = axis * control_h - geom.inset;
            return geom.travel > 0.0f ? std::clamp(px / geom.travel, 0.0f, 1.0f) : 0.0f;
        }
        const float px = axis * control_w - geom.inset;
        return geom.travel > 0.0f ? std::clamp(px / geom.travel, 0.0f, 1.0f) : 0.0f;
    };

    // Animation state clip (single slider glides between values).
    float animated_fraction = logic::fraction_of(values, current.lower);
    if (ui) {
        const AnimStep step = ui->anim().step("slider", "state", animated_fraction);
        animated_fraction = std::clamp(step.t(), 0.0f, 1.0f);
    }

    float span_start = 0.0f;
    float span_end = 0.0f;
    if (range) {
        const float p0 = track_fraction_of(current.lower);
        const float p1 = track_fraction_of(current.upper);
        span_start = std::min(p0, p1);
        span_end = std::max(p0, p1);
    } else {
        const float p_min = track_fraction_of(values.min);
        const float p_val = ui ? std::clamp(
            (geom.travel > 0.0f
                 ? ((vertical ? (values.inverted ? animated_fraction : 1.0f - animated_fraction)
                              : ((values.inverted != values.rtl)
                                     ? 1.0f - animated_fraction
                                     : animated_fraction)) *
                        geom.travel) /
                       geom.travel
                 : 0.0f),
            0.0f, 1.0f)
                              : track_fraction_of(current.lower);
        span_start = std::min(p_min, p_val);
        span_end = std::max(p_min, p_val);
    }

    const StateFlags global_flags = flags_for_thumb(-1);
    Element track = div()
                        .absolute()
                        .left(track_x)
                        .top(track_y)
                        .w(px(track_w))
                        .h(px(track_h))
                        .key(node_key + ".track");
    style_element(track, style.track, global_flags);

    float fill_x = 0.0f, fill_y = 0.0f, fill_w = 0.0f, fill_h = 0.0f;
    if (vertical) {
        fill_x = 0.0f;
        fill_y = span_start * track_h;
        fill_w = track_w;
        fill_h = std::max(0.0f, (span_end - span_start) * track_h);
    } else {
        fill_x = span_start * track_w;
        fill_y = 0.0f;
        fill_w = std::max(0.0f, (span_end - span_start) * track_w);
        fill_h = track_h;
    }
    Element fill = div()
                       .absolute()
                       .left(fill_x)
                       .top(fill_y)
                       .w(px(fill_w))
                       .h(px(fill_h))
                       .key(node_key + ".fill");
    style_element(fill, style.fill, global_flags);
    track.child(fill);

    root.child(track);

    // ── Thumbs + focus ring ────────────────────────────────────────────────
    const auto make_thumb = [&](float value, int index, const std::string& suffix,
                                const logic::ResolvedPartStyle& thumb_style,
                                bool use_animated) {
        float axis = logic::visual_fraction(values, value);
        if (use_animated && ui && !range) axis = visual_axis_from_fraction(values, animated_fraction);
        const ThumbBox box = thumb_box(values, geom, axis);
        const std::string thumb_key = node_key + suffix;
        Element thumb = div()
                            .absolute()
                            .left(box.x)
                            .top(box.y)
                            .w(px(values.thumb_size))
                            .h(px(values.thumb_size))
                            .key(thumb_key)
                            .focusable(!disabled && values.focusable);
        const bool thumb_focused = index == 0 ? thumb0_focused : thumb1_focused;
        style_element(thumb, thumb_style, flags_for_thumb(index));
        // Focus ring is a child of the thumb so the root default still has
        // exactly the legacy track+thumb children and the ring moves with it.
        const float ring_offset = style.focus_ring_offset;
        const float ring_size = values.thumb_size + 2.0f * ring_offset;
        Element ring = div()
                           .absolute()
                           .left(-ring_offset)
                           .top(-ring_offset)
                           .w(px(ring_size))
                           .h(px(ring_size))
                           .ignore_pointer(true)
                           .key(thumb_key + ".focus_ring");
        style_element(ring, style.focus_ring, flags_for_thumb(index));
        if (!thumb_focused || disabled) {
            ring.style().opacity = 0.0f;
        }
        thumb.child(ring);
        if (ui) {
            const std::string hover_clip(ui->components().animation("slider", "hover_thumb"));
            if (!hover_clip.empty()) {
                anim::motion_hover(*ui, thumb, "slider", "hover_thumb", hover_clip);
            }
            const std::string press_clip(ui->components().animation("slider", "press_thumb"));
            if (!press_clip.empty()) {
                anim::motion_press(*ui, thumb, "slider", "press_thumb", press_clip);
            }
        }
        return thumb;
    };

    if (range) {
        Element lower_thumb = make_thumb(current.lower, 0, ".thumb", style.thumb, true);
        root.child(lower_thumb);
        Element upper_thumb = make_thumb(current.upper, 1, ".thumb_upper", style.thumb_upper, false);
        root.child(upper_thumb);
    } else {
        Element thumb = make_thumb(current.lower, 0, ".thumb", style.thumb, true);
        root.child(thumb);
    }

    // ── Ticks and tick labels ──────────────────────────────────────────────
    if (has_ticks) {
        Element ticks = div()
                            .absolute()
                            .left(vertical ? control_x + control_w + style.tick_gap
                                            : track_x)
                            .top(vertical ? track_y
                                          : control_y + control_h + style.tick_gap)
                            .w(px(vertical ? style.tick_length + tick_label_w : track_w))
                            .h(px(vertical ? track_h : style.tick_length +
                                                              (any_tick_label
                                                                   ? style.tick_label_font_size *
                                                                             1.25f +
                                                                         style.tick_label_gap
                                                                   : 0.0f)))
                            .ignore_pointer(true)
                            .key(node_key + ".ticks");
        for (size_t i = 0; i < tick_marks.size(); ++i) {
            const SliderTick& tick = tick_marks[i];
            const float p = track_fraction_of(tick.value);
            if (vertical) {
                Element mark = div()
                                   .absolute()
                                   .left(0.0f)
                                   .top(p * track_h - style.tick_thickness * 0.5f)
                                   .w(px(style.tick_length))
                                   .h(px(style.tick_thickness))
                                   .ignore_pointer(true)
                                   .key(node_key + ".tick." + std::to_string(i));
                style_element(mark, style.ticks, StateFlags{});
                ticks.child(mark);
            } else {
                Element mark = div()
                                   .absolute()
                                   .left(p * track_w - style.tick_thickness * 0.5f)
                                   .top(0.0f)
                                   .w(px(style.tick_thickness))
                                   .h(px(style.tick_length))
                                   .ignore_pointer(true)
                                   .key(node_key + ".tick." + std::to_string(i));
                style_element(mark, style.ticks, StateFlags{});
                ticks.child(mark);
            }
            const bool show_label = !tick.label.empty() || values.show_tick_labels;
            if (show_label) {
                const std::string label_text = logic::format_tick_label(values, tick);
                Element label = text(label_text)
                                    .absolute()
                                    .text_selectable(false)
                                    .ignore_pointer(true)
                                    .key(node_key + ".tick_label." + std::to_string(i));
                style_element(label, style.tick_labels, StateFlags{});
                label.text_size(style.tick_label_font_size);
                if (vertical) {
                    label.left(style.tick_length + style.tick_label_gap)
                        .top(p * track_h - style.tick_label_font_size * 0.65f);
                } else {
                    const float w =
                        measure_text_width(label_text, style.tick_label_font_size);
                    label.left(p * track_w - w * 0.5f)
                        .top(style.tick_length + style.tick_label_gap);
                }
                ticks.child(label);
            }
        }
        root.child(ticks);
    }

    // ── Label / description / value readout / bubble ───────────────────────
    if (has_label) {
        Element label = text(values.label)
                            .absolute()
                            .left(0.0f)
                            .top(0.0f)
                            .w(px(control_w))
                            .text_selectable(false)
                            .ignore_pointer(true)
                            .ellipsis()
                            .key(node_key + ".label");
        style_element(label, style.label, StateFlags{});
        label.text_size(style.label_font_size);
        root.child(label);
    }
    if (has_value_readout) {
        const std::string display =
            range ? logic::format_value(values, current.lower) + " - " +
                        logic::format_value(values, current.upper)
                  : logic::format_value(values, current.lower);
        Element readout = text(display)
                              .absolute()
                              .right(0.0f)
                              .top(0.0f)
                              .text_selectable(false)
                              .ignore_pointer(true)
                              .key(node_key + ".value");
        style_element(readout, style.value, StateFlags{});
        readout.text_size(style.value_font_size);
        root.child(readout);
    }
    if (has_desc) {
        const float desc_y = control_y + control_h + tick_area_h + style.description_gap;
        Element desc = text(values.description)
                           .absolute()
                           .left(0.0f)
                           .top(desc_y)
                           .w(px(control_w))
                           .text_selectable(false)
                           .ignore_pointer(true)
                           .key(node_key + ".description");
        style_element(desc, style.description, StateFlags{});
        desc.text_size(style.description_font_size);
        root.child(desc);
    }
    if (has_bubble) {
        const std::string display =
            range ? logic::format_value(values, current.lower) + " - " +
                        logic::format_value(values, current.upper)
                  : logic::format_value(values, current.lower);
        const float text_w = measure_text_width(display, style.bubble_font_size);
        const float bubble_w = text_w + 2.0f * style.bubble_padding_x +
                               2.0f * style.bubble_border_width + 2.0f;
        const float active_axis = logic::visual_fraction(
            values, active_index == 0 ? current.lower : current.upper);
        const ThumbBox tb = thumb_box(values, geom, active_axis);
        float bubble_x = 0.0f, bubble_y = 0.0f;
        if (vertical) {
            bubble_x = std::clamp(tb.x + tb.size + style.bubble_gap, 0.0f,
                                  std::max(0.0f, total_w - bubble_w));
            bubble_y = std::clamp(tb.y + tb.size * 0.5f - bubble_h * 0.5f, 0.0f,
                                  std::max(0.0f, total_h - bubble_h));
        } else {
            bubble_x = std::clamp(tb.x + tb.size * 0.5f - bubble_w * 0.5f, 0.0f,
                                  std::max(0.0f, total_w - bubble_w));
            bubble_y = std::max(0.0f, tb.y - bubble_h - style.bubble_gap);
        }
        Element bubble = div()
                             .absolute()
                             .left(bubble_x)
                             .top(bubble_y)
                             .w(px(bubble_w))
                             .h(px(bubble_h))
                             .flex()
                             .items_center()
                             .justify_center()
                             .ignore_pointer(true)
                             .key(node_key + ".bubble");
        style_element(bubble, style.bubble, StateFlags{});
        Element bubble_text = text(display)
                                  .text_selectable(false)
                                  .ignore_pointer(true)
                                  .key(node_key + ".bubble.text");
        if (style.bubble.base.has_text_color) {
            bubble_text.text_color(style.bubble.base.text_color);
        }
        bubble_text.text_size(style.bubble_font_size);
        bubble.child(bubble_text);
        root.child(bubble);
    }

    // ── Interaction wiring ─────────────────────────────────────────────────
    if (!disabled) {
        Callbacks cb;
        cb.range = range;
        cb.change = values.on_change;
        cb.start = values.on_change_start;
        cb.end = values.on_change_end;
        cb.commit = values.on_commit;
        cb.range_change = values.on_range_change;
        cb.range_start = values.on_range_change_start;
        cb.range_end = values.on_range_change_end;
        cb.range_commit = values.on_range_commit;

        auto interaction = std::make_shared<Interaction>();
        interaction->ctx = ctx;
        interaction->cfg = std::make_shared<SliderProps>(values);
        interaction->cb = std::move(cb);
        interaction->geom = geom;

        root.drag_vertical(vertical);
        root.on_drag_begin([interaction](float normalized) {
            interaction->drag_begin(normalized);
        });
        root.on_drag([interaction](float normalized) {
            interaction->drag_step(normalized);
        });
        root.on_drag_end([interaction](float normalized) {
            interaction->drag_end(normalized);
        });
        root.focusable(values.focusable);
        if (values.focusable) {
            root.on_key([interaction](int key, int action, int mods) {
                return interaction->key(key, action, mods);
            });
        }
        if (values.wheel_enabled) {
            root.on_wheel([interaction](float dx, float dy) {
                return interaction->wheel(dx, dy);
            });
        }
        if (values.reset_on_double_click) {
            root.on_double_click([interaction]() { interaction->double_click(); });
        }
    }

    return root;
}

} // namespace

Element build(const SliderProps& props) { return build_slider_impl(props, nullptr); }

Element build(const SliderProps& props, Ui& ui) { return build_slider_impl(props, &ui); }

} // namespace bamboo::slider
