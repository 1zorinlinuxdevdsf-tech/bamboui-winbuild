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

#include "shader_surface_runtime.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo::render {

namespace {
using namespace bamboo::shadersurface;

uint32_t event_code(SurfaceEventKind kind) {
    switch (kind) {
        case SurfaceEventKind::Click: return 1;
        case SurfaceEventKind::PointerDown: return 2;
        case SurfaceEventKind::PointerUp: return 3;
        case SurfaceEventKind::PointerMove: return 4;
        case SurfaceEventKind::Drag: return 5;
        case SurfaceEventKind::Cancel: return 6;
    }
    return 0;
}
} // namespace

void SurfaceRuntime::configure(const ShaderSurfaceManifest* manifest,
                               uint64_t state_instance_id) {
    m_manifest = manifest;
    m_instance_id = state_instance_id;
    reset();
}

void SurfaceRuntime::reset() {
    m_initialized = false;
    m_host_origin = 0.0;
    m_last_raw_time = 0.0;
    m_intro_origin = 0.0;
    m_intro_generation = 0;
    m_reset_generation = 0;
    m_pointer_x = 0.5f;
    m_pointer_y = 0.5f;
    m_velocity_x = 0.0f;
    m_velocity_y = 0.0f;
    m_presence = 0.0f;
    m_intro_age = 0.0f;
    m_intro_progress = 1.0f;
    m_effective_time = 0.0;
    m_pointer_down = false;
    m_drag_x = 0.5f;
    m_drag_y = 0.5f;
    m_drag_travel = 0.0f;
    m_last_click_x = 0.5f;
    m_last_click_y = 0.5f;
    m_last_click_time = -1.0;
    m_click_count = 0;
}

void SurfaceRuntime::update(const SurfaceRuntimeInputs& in,
                            SurfaceRuntimeFrame& out) {
    out = SurfaceRuntimeFrame{};
    const ShaderSurfaceManifest* m = in.manifest;
    if (!m) return;
    const float box_w = std::max(1.0f, in.box_w);
    const float box_h = std::max(1.0f, in.box_h);
    const bool has_override = in.controls.has_time_override;
    // Local clock starts at 0 when the surface is created (React Bits intro
    // and animations begin on mount regardless of host uptime). A time
    // override replaces the local clock directly for deterministic seeks.
    const bool paused = in.controls.paused;
    if (!m_initialized && !has_override) m_host_origin = in.host_time;
    if (m_initialized && m_was_paused && !paused && !has_override) {
        // Resume local time without charging the paused interval.
        m_host_origin = in.host_time - m_last_raw_time;
    }
    double raw_time;
    if (has_override) raw_time = in.controls.time_override;
    else if (paused && m_initialized) raw_time = m_last_raw_time;
    else raw_time = in.host_time - m_host_origin;
    const double speed = double(m->time.speed) * double(in.controls.time_speed);
    const double offset = m->time.offset + in.controls.time_offset;
    const double effective = raw_time * speed + offset;

    double dt = 0.0;
    if (!m_initialized) {
        m_initialized = true;
        m_last_raw_time = raw_time;
        m_intro_origin = 0.0; // local time starts at mount; override seeks it
        m_intro_generation = in.controls.intro_generation;
        m_reset_generation = in.controls.reset_generation;
        m_pointer_x = in.pointer_inside ? std::clamp(in.pointer_x / box_w, 0.0f, 1.0f)
                                        : 0.5f;
        m_pointer_y = in.pointer_inside ? std::clamp(in.pointer_y / box_h, 0.0f, 1.0f)
                                        : 0.5f;
        m_presence = 0.0f;
    } else {
        dt = paused ? 0.0 : std::clamp(raw_time - m_last_raw_time, 0.0, kSurfaceMaxFrameDt);
        m_last_raw_time = raw_time;
        if (in.controls.reset_generation != m_reset_generation) {
            m_reset_generation = in.controls.reset_generation;
            out.reset_state = true;
        }
        if (in.controls.intro_generation != m_intro_generation) {
            m_intro_generation = in.controls.intro_generation;
            m_intro_origin = raw_time;
        }
    }

    // ── Pointer target / spring or easing ────────────────────────────────
    const float target_x = in.pointer_inside
                               ? std::clamp(in.pointer_x / box_w, 0.0f, 1.0f)
                               : (m->pointer.spring ? 0.5f : m_pointer_x);
    const float target_y = in.pointer_inside
                               ? std::clamp(in.pointer_y / box_h, 0.0f, 1.0f)
                               : (m->pointer.spring ? 0.5f : m_pointer_y);
    const float prev_x = m_pointer_x;
    const float prev_y = m_pointer_y;
    if (dt > 0.0) {
        if (m->pointer.spring) {
            const int substeps = std::clamp(int(m->pointer.substeps), 1,
                                            kSurfaceMaxPointerSubsteps);
            const float k = m->pointer.stiffness;
            const float c = m->pointer.damping;
            const float h = float(dt) / float(substeps);
            for (int i = 0; i < substeps; ++i) {
                m_velocity_x += (k * (target_x - m_pointer_x) - c * m_velocity_x) * h;
                m_velocity_y += (k * (target_y - m_pointer_y) - c * m_velocity_y) * h;
                m_pointer_x += m_velocity_x * h;
                m_pointer_y += m_velocity_y * h;
            }
            m_pointer_x = std::clamp(m_pointer_x, -0.5f, 1.5f);
            m_pointer_y = std::clamp(m_pointer_y, -0.5f, 1.5f);
        } else {
            if (in.pointer_inside) {
                if (m->pointer.ease <= 0.0f) {
                    m_pointer_x = target_x;
                    m_pointer_y = target_y;
                } else {
                    const float alpha =
                        1.0f - float(std::exp(-dt / double(m->pointer.ease)));
                    m_pointer_x += (target_x - m_pointer_x) * alpha;
                    m_pointer_y += (target_y - m_pointer_y) * alpha;
                }
            }
            if (dt > 1e-6) {
                m_velocity_x = float((m_pointer_x - prev_x) / dt);
                m_velocity_y = float((m_pointer_y - prev_y) / dt);
            }
        }
        const float presence_target = in.pointer_inside ? 1.0f : 0.0f;
        float ease = in.pointer_inside ? m->pointer.enter_ease : m->pointer.leave_ease;
        if (ease <= 0.0f) ease = m->pointer.ease;
        if (ease <= 0.0f) {
            m_presence = presence_target;
        } else {
            const float alpha = 1.0f - float(std::exp(-dt / double(ease)));
            m_presence += (presence_target - m_presence) * alpha;
            if (std::fabs(m_presence - presence_target) < 1e-5f) m_presence = presence_target;
        }
    }

    // ── Events ───────────────────────────────────────────────────────────
    uint32_t frame_kind = 0;
    float frame_x = 0.5f, frame_y = 0.5f;
    float click_strength = 0.0f;
    if (!paused) for (const SurfaceEvent& ev : in.events) {
        const double stamp = ev.time >= 0.0 ? ev.time : raw_time;
        const float ex = std::clamp(ev.x, 0.0f, 1.0f);
        const float ey = std::clamp(ev.y, 0.0f, 1.0f);
        frame_kind = event_code(ev.kind);
        frame_x = ex;
        frame_y = ey;
        switch (ev.kind) {
            case SurfaceEventKind::Click: {
                const float strength = std::max(0.0f, ev.strength);
                click_strength += strength;
                m_last_click_x = ex;
                m_last_click_y = ey;
                m_last_click_time = stamp;
                ++m_click_count;
                break;
            }
            case SurfaceEventKind::PointerDown:
                m_pointer_down = true;
                m_drag_x = ex;
                m_drag_y = ey;
                m_drag_travel = 0.0f;
                break;
            case SurfaceEventKind::PointerMove:
            case SurfaceEventKind::Drag: {
                const bool moving = m_pointer_down || ev.kind == SurfaceEventKind::Drag;
                if (moving) {
                    const float dx = ex - m_drag_x;
                    const float dy = ey - m_drag_y;
                    m_drag_travel += std::sqrt(dx * dx + dy * dy);
                    m_drag_x = ex;
                    m_drag_y = ey;
                }
                break;
            }
            case SurfaceEventKind::PointerUp:
                m_drag_x = ex;
                m_drag_y = ey;
                m_pointer_down = false;
                break;
            case SurfaceEventKind::Cancel:
                m_pointer_down = false;
                break;
        }
    }
    if (click_strength > 0.0f) {
        frame_kind = 1; // click wins over whatever else arrived this frame
    }

    // ── Intro / time ─────────────────────────────────────────────────────
    if (m->time.intro_ms > 0.0) {
        const double age = std::max(0.0, raw_time - m_intro_origin);
        m_intro_age = float(age);
        m_intro_progress = float(std::clamp(age / (m->time.intro_ms / 1000.0), 0.0, 1.0));
    } else {
        m_intro_age = 0.0f;
        m_intro_progress = 1.0f;
    }
    m_effective_time = effective;
    m_was_paused = paused;

    // ── Uniform packing (112 floats = 448 bytes) ─────────────────────────
    auto& u = out.uniforms;
    u[0] = float(in.target_w);
    u[1] = float(in.target_h);
    u[2] = box_w;
    u[3] = box_h;
    u[4] = float(effective);
    u[5] = in.scale;
    if (in.pointer_inside) {
        u[6] = in.pointer_x;
        u[7] = in.pointer_y;
    } else {
        u[6] = -10000.0f;
        u[7] = -10000.0f;
    }
    for (int i = 0; i < 4; ++i) {
        const Color c = in.theme_colors[size_t(i)];
        u[8 + i * 4 + 0] = float(c.r) / 255.0f;
        u[8 + i * 4 + 1] = float(c.g) / 255.0f;
        u[8 + i * 4 + 2] = float(c.b) / 255.0f;
        u[8 + i * 4 + 3] = float(c.a) / 255.0f;
    }
    for (int i = 0; i < kSurfaceParamSlots * 4; ++i) {
        u[24 + i] = in.packed_params[size_t(i)];
    }
    u[88] = m_pointer_x;
    u[89] = m_pointer_y;
    u[90] = m_presence;
    u[91] = in.pointer_inside ? 1.0f : 0.0f;
    const float speed_mag = std::sqrt(m_velocity_x * m_velocity_x +
                                      m_velocity_y * m_velocity_y);
    u[92] = m_velocity_x;
    u[93] = m_velocity_y;
    u[94] = speed_mag;
    u[95] = 0.0f;
    u[96] = frame_x;
    u[97] = frame_y;
    u[98] = click_strength;
    u[99] = float(frame_kind);
    const float age = m_last_click_time >= 0.0
                          ? float(std::max(0.0, raw_time - m_last_click_time))
                          : -1.0f;
    u[100] = m_last_click_x;
    u[101] = m_last_click_y;
    u[102] = age;
    u[103] = float(m_click_count % 4096u);
    u[104] = m_drag_x;
    u[105] = m_drag_y;
    u[106] = m_pointer_down ? 1.0f : 0.0f;
    u[107] = m_drag_travel;
    u[108] = m_intro_age;
    u[109] = float(dt);
    u[110] = m_intro_progress;
    u[111] = float(speed);

    out.raw_time = raw_time;
    out.effective_time = effective;
    out.dt = dt;
    out.pointer_x = m_pointer_x;
    out.pointer_y = m_pointer_y;
    out.presence = m_presence;
    out.velocity_x = m_velocity_x;
    out.velocity_y = m_velocity_y;
    out.intro_age = m_intro_age;
    out.intro_progress = m_intro_progress;
    out.event_strength = click_strength;
    out.event_kind = frame_kind;
}

} // namespace bamboo::render
