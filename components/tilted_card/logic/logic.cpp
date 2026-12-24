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

#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/filter.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <cmath>

namespace bamboo::tiltedcard {
namespace logic {

bool spring_step(float& value, float& velocity, float target, float omega, float zeta, float dt) {
    if (dt <= 0.0f) {
        return !(std::fabs(target - value) < 0.001f && std::fabs(velocity) < 0.01f);
    }
    const int steps = std::max(1, int(std::ceil(dt / (1.0f / 240.0f))));
    const float h = dt / float(steps);
    for (int i = 0; i < steps; ++i) {
        velocity += (omega * omega * (target - value) - 2.0f * zeta * omega * velocity) * h;
        value += velocity * h;
    }
    const bool settled = std::fabs(target - value) < 0.001f && std::fabs(velocity) < 0.01f;
    if (settled) {
        value = target;
        velocity = 0.0f;
    }
    return !settled;
}

float smoother(float t) {
    const float x = std::clamp(t, 0.0f, 1.0f);
    return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
}

void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    style.anim_rotate_x_deg = state.rotate_x.get();
    style.anim_rotate_y_deg = state.rotate_y.get();
    style.anim_perspective_px = std::max(1.0f, props.perspective);
    style.anim_scale = state.scale.get();
    style.anim_offset_y = state.translate_y.get();
    style.opacity = std::clamp(state.opacity.get(), 0.0f, 1.0f);
}

void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    const Theme& th = Theme::current();
    const Color glare_color = shadersurface::resolve_color(props.glare_color, th.fg);
    const float amount = std::clamp(state.glare.get(), 0.0f, 1.0f);
    const float w = std::max(1.0f, props.image_width);
    const float h = std::max(1.0f, props.image_height);
    const float diag = 0.5f * std::sqrt(w * w + h * h);
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    g.radial_cx = std::clamp(state.glare_x.get(), 0.0f, 100.0f);
    g.radial_cy = std::clamp(state.glare_y.get(), 0.0f, 100.0f);
    g.radial_rx = diag / w * 100.0f;
    g.radial_ry = diag / h * 100.0f;
    // CSS farthest-corner stops [0, .09, .18, .27, .36, .45, .54, .60]
    // collapsed to 4 stops (renderer limit): 0, 18%, 36%, 60%.
    static constexpr float kPos[4] = {0.0f, 0.18f, 0.36f, 0.60f};
    static constexpr float kAlpha[4] = {0.34f, 0.285f, 0.108f, 0.0f};
    g.stop_count = 4;
    for (int i = 0; i < 4; ++i) {
        Color c = glare_color;
        c.a = uint8_t(std::clamp(amount * kAlpha[i] * 255.0f, 0.0f, 255.0f) + 0.5f);
        g.stops[i] = {c, kPos[i], true};
    }
    g.from = g.stops[0].color;
    g.to = g.stops[3].color;
    style.gradient = g;
    style.bg = colors::transparent;
    style.opacity = amount > 0.001f ? 1.0f : 0.0f;
}

void apply_shadow_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    (void)props;
    style.anim_offset_x = state.shadow_offset_x.get();
    style.anim_offset_y = state.shadow_offset_y.get();
    style.anim_scale_x = state.shadow_scale_x.get();
    style.anim_scale_y = state.shadow_scale_y.get();
    style.opacity = std::clamp(state.shadow_opacity.get(), 0.0f, 1.0f);
    style.filter.count = 1;
    style.filter.ops[0].kind = FilterKind::Blur;
    style.filter.ops[0].amount = 20.0f;
}

void apply_caption_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state) {
    (void)props;
    style.opacity = std::clamp(state.caption_opacity.get(), 0.0f, 1.0f);
    style.anim_offset_x = state.caption_offset_x.get();
    style.anim_offset_y = state.caption_offset_y.get();
    style.anim_rotate_deg = state.caption_rotation.get();
}

} // namespace logic

void TiltedCardState::move(float x, float y, float width, float height) {
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    const float next_nx = std::clamp((x - w * 0.5f) / (w * 0.5f), -1.0f, 1.0f);
    const float next_ny = std::clamp((y - h * 0.5f) / (h * 0.5f), -1.0f, 1.0f);
    if (!pointer_inside) {
        cap_x = x;
        cap_y = y;
        pointer_vx = 0.0f;
    } else {
        const float dx = x - pointer_x;
        const float inst = dx / (1.0f / 60.0f);
        pointer_vx += (inst - pointer_vx) * 0.5f;
    }
    pointer_nx = next_nx;
    pointer_ny = next_ny;
    pointer_x = x;
    pointer_y = y;
    pointer_inside = true;
}

void TiltedCardState::leave() {
    pointer_inside = false;
    pointer_vx = 0.0f;
}

bool TiltedCardState::step(double dt_in, const TiltedCardProps& props) {
    const float dt = std::clamp(float(dt_in), 0.0f, 0.05f);
    time += dt;
    if (props.intro && !intro_started) {
        rotate_x.set(16.0f);
        translate_y.set(22.0f);
        opacity_value = 0.0f;
        opacity.set(0.0f);
        intro_elapsed = 0.0f;
        intro_started = true;
    }
    if (props.intro) intro_elapsed += dt;
    const bool settle = !props.intro || intro_elapsed >= props.intro_delay;
    const bool hovering = pointer_inside;
    float input_x = 0.0f, input_y = 0.0f;
    if (hovering) {
        input_x = pointer_nx;
        input_y = pointer_ny;
    } else if (props.floating) {
        input_x = 0.32f * std::sin(time * 0.62f) + 0.12f * std::sin(time * 1.31f + 0.7f);
        input_y = 0.26f * std::sin(time * 0.83f + 1.9f) + 0.10f * std::sin(time * 1.57f);
    }
    if (props.axis == "horizontal") input_y = 0.0f;
    if (props.axis == "vertical") input_x = 0.0f;
    const float sign = props.reverse ? -1.0f : 1.0f;
    const float amplitude = std::clamp(props.rotate_amplitude, 0.0f, 60.0f);
    const float smoothness = std::clamp(props.smoothness, 0.0f, 1.0f);
    const float omega = 20.0f * std::pow(0.2f, smoothness);
    const float zeta = 1.0f - 0.3f * smoothness;
    const float lifted = hovering ? 1.0f : 0.0f;

    float rx = rotate_x.get(), vrx_l = vrx;
    float ry = rotate_y.get(), vry_l = vry;
    float ty = translate_y.get(), vty_l = vty;
    float lift_v = lift.get(), vlift_l = vlift;
    float press_v = press.get(), vpress_l = vpress;
    float shown_v = shown, vshown_l = vshown;
    float tip_v = tip, vtip_l = vtip;
    float flip_v = flip, vflip_l = vflip;

    bool busy = false;
    busy |= logic::spring_step(rx, vrx_l, settle ? -input_y * amplitude * sign : rx, omega, zeta, dt);
    busy |= logic::spring_step(ry, vry_l, settle ? input_x * amplitude * sign : ry, omega, zeta, dt);
    const float ty_target = settle ? (props.floating && !hovering ? -4.0f * std::sin(time * 0.9f) : 0.0f) : ty;
    busy |= logic::spring_step(ty, vty_l, ty_target, omega * 0.8f, 0.9f, dt);
    busy |= logic::spring_step(lift_v, vlift_l, lifted, omega, std::max(zeta, 0.85f), dt);
    busy |= logic::spring_step(press_v, vpress_l, (pressed && !press_moved) ? 1.0f : 0.0f, 26.0f, 0.8f, dt);
    busy |= logic::spring_step(flip_v, vflip_l, 0.0f, 9.5f, 0.72f, dt);

    if (settle && opacity_value < 1.0f) {
        opacity_value = std::min(1.0f, opacity_value + dt / 0.45f);
        busy = true;
    }
    const float scale_v = 1.0f + (props.scale_on_hover - 1.0f) * lift_v - 0.02f * press_v;
    const float reach = std::max(amplitude, 1.0f);
    const float gx = 50.0f + (ry / reach) * 46.0f;
    const float gy = 50.0f - (rx / reach) * 46.0f;
    const float energy = std::min(1.0f, std::hypot(rx, ry) / reach);
    const float intro_fade = opacity_value < 1.0f ? logic::smoother(opacity_value) : 1.0f;
    const float glare_amt = std::clamp(props.glare, 0.0f, 1.0f) * std::max(lift_v, energy) * intro_fade;

    const float rad_x = rx * 3.14159265358979323846f / 180.0f;
    const float rad_y = ry * 3.14159265358979323846f / 180.0f;
    const float shadow_strength = std::clamp(props.shadow, 0.0f, 1.0f) * intro_fade;
    const float sh_ox = -std::sin(rad_y) * 22.0f;
    const float sh_oy = 12.0f + 16.0f * lift_v + std::sin(rad_x) * 18.0f - ty * 0.6f;
    const float turn = std::fabs(std::cos(flip_v * 3.14159265358979323846f / 180.0f));
    const float spread = scale_v * (0.86f + 0.04f * lift_v);

    const float show_target = (props.show_tooltip && !props.caption_text.empty() && hovering) ? 1.0f : 0.0f;
    busy |= logic::spring_step(shown_v, vshown_l, show_target, 16.0f, 1.0f, dt);
    const float follow = 1.0f - std::exp(-dt / 0.035f);
    cap_x += (pointer_x - cap_x) * follow;
    cap_y += (pointer_y - cap_y) * follow;
    if (std::fabs(pointer_x - cap_x) + std::fabs(pointer_y - cap_y) > 0.2f) busy = true;
    pointer_vx *= std::exp(-dt / 0.08f);
    busy |= logic::spring_step(tip_v, vtip_l, std::clamp(-pointer_vx * 0.012f, -14.0f, 14.0f), 18.0f, 0.62f, dt);

    vrx = vrx_l; vry = vry_l; vty = vty_l; vlift = vlift_l;
    vpress = vpress_l; vshown = vshown_l; vtip = vtip_l; vflip = vflip_l;
    flip = flip_v; shown = shown_v; tip = tip_v;

    rotate_x.set(rx);
    rotate_y.set(ry);
    translate_y.set(ty);
    lift.set(lift_v);
    press.set(press_v);
    scale.set(scale_v);
    glare_x.set(gx);
    glare_y.set(gy);
    glare.set(glare_amt);
    opacity.set(opacity_value);
    shadow_offset_x.set(sh_ox);
    shadow_offset_y.set(sh_oy);
    shadow_scale_x.set(spread * (0.2f + 0.8f * turn));
    shadow_scale_y.set(spread);
    shadow_opacity.set(shadow_strength * (0.6f + 0.4f * lift_v));
    caption_opacity.set(std::max(0.0f, shown_v));
    caption_offset_x.set(cap_x);
    caption_offset_y.set(cap_y);
    caption_rotation.set(tip_v);

    busy_ = busy || !settle || props.floating;
    return busy_;
}

} // namespace bamboo::tiltedcard
