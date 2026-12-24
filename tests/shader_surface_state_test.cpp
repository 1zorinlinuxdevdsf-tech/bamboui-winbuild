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

// Shader surface state expansion tests: new manifest schema (state textures,
// passes, pointer springs, time block), controlled validation errors,
// deterministic SurfaceRuntime (pointer spring/easing, event queue, drag,
// click aging, time override/offset/speed, intro restart/reset) and GPU
// multi-pass state execution + readback for Orb/Galaxy/RippleGrid.

#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <bamboo/ui/theme.hpp>

#include "gpu/bridge.hpp"
#include "render/shader_surface_gpu.hpp"
#include "render/shader_surface_runtime.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

std::array<float, bamboo::shadersurface::kSurfaceParamSlots * 4> packed(
    const std::shared_ptr<bamboo::shadersurface::ShaderSurfaceState>& state) {
    std::array<float, bamboo::shadersurface::kSurfaceParamSlots * 4> out{};
    const auto& p = state->params();
    for (int s = 0; s < bamboo::shadersurface::kSurfaceParamSlots; ++s)
        for (int c = 0; c < 4; ++c) out[size_t(s * 4 + c)] = p[size_t(s)][size_t(c)];
    return out;
}

bamboo::render::SurfaceRuntimeInputs make_inputs(
    const bamboo::shadersurface::ShaderSurfaceManifest* manifest,
    const bamboo::shadersurface::ShaderSurfaceControls& controls,
    const std::array<float, 64>& params, double host_time, float w = 320.0f,
    float h = 180.0f, bool inside = false, float px = 0.0f, float py = 0.0f) {
    using namespace bamboo;
    render::SurfaceRuntimeInputs in;
    in.manifest = manifest;
    in.controls = controls;
    in.packed_params = params;
    for (int i = 0; i < 4; ++i)
        in.theme_colors[size_t(i)] = Color{uint8_t(20 + i * 40), uint8_t(30 + i * 30),
                                          uint8_t(50 + i * 20), 255};
    in.box_w = w;
    in.box_h = h;
    in.pointer_inside = inside;
    in.pointer_x = px;
    in.pointer_y = py;
    in.scale = 1.0f;
    in.target_w = uint32_t(w);
    in.target_h = uint32_t(h);
    in.host_time = host_time;
    return in;
}

int diff_pixels(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b,
                int threshold = 6) {
    if (a.size() != b.size()) return 999999;
    int n = 0;
    for (size_t i = 0; i + 3 < a.size(); i += 4) {
        if (std::abs(int(a[i]) - int(b[i])) > threshold ||
            std::abs(int(a[i + 1]) - int(b[i + 1])) > threshold ||
            std::abs(int(a[i + 2]) - int(b[i + 2])) > threshold ||
            std::abs(int(a[i + 3]) - int(b[i + 3])) > threshold) {
            ++n;
        }
    }
    return n;
}

struct GpuHarness {
    bamboo::gpu::Device* device = nullptr;
    bamboo::gpu::PipelineCache* cache = nullptr;
    wgpu::TextureView white_raw{};
    const bamboo::shadersurface::ShaderSurfaceManifest* manifest = nullptr;
    std::shared_ptr<bamboo::shadersurface::ShaderSurfaceState> state;
    bamboo::render::SurfaceRuntime runtime;
    bamboo::render::ShaderSurfaceGpuPlan plan;
    bamboo::gpu::OffscreenTarget target;
    uint32_t width = 96;
    uint32_t height = 96;
    bool ok = false;

    bool init(bamboo::gpu::Device& dev, bamboo::gpu::PipelineCache& pc,
              const wgpu::TextureView& white, const char* preset,
              const std::map<std::string, double, std::less<>>& numbers = {},
              double start_override = 0.5) {
        device = &dev;
        cache = &pc;
        white_raw = white;
        using namespace bamboo;
        using namespace bamboo::shadersurface;
        ShaderSurfaceLibrary& lib = library();
        if (lib.size() == 0) lib.load();
        manifest = lib.find(preset);
        if (!manifest) return false;
        ShaderSurfaceProps props;
        props.preset = preset;
        props.width = float(width);
        props.height = float(height);
        props.time_override = start_override;
        props.numbers = numbers;
        state = make_state(props);
        if (!state || state->failed()) return false;
        if (!plan.init(dev, pc, *manifest, nullptr)) return false;
        if (!plan.resize(width, height, nullptr)) return false;
        runtime.configure(manifest, state->instance_id());
        target = dev.create_offscreen_target(width, height,
                                             gpu::TextureFormat::RGBA8Unorm, false);
        ok = target.valid();
        return ok;
    }

    void frame(double time, bool click = false, float cx = 0.5f, float cy = 0.5f,
               bool read = false, std::vector<uint8_t>* out = nullptr) {
        using namespace bamboo;
        if (click) state->click(cx, cy, 1.0f);
        state->set_time_override(time);
        render::SurfaceRuntimeInputs in;
        in.manifest = manifest;
        in.controls = state->runtime_controls();
        in.events = state->take_events();
        in.packed_params = packed(state);
        for (int i = 0; i < 4; ++i)
            in.theme_colors[size_t(i)] = Color{uint8_t(16 + i * 12), uint8_t(20 + i * 10),
                                              uint8_t(30 + i * 14), 255};
        in.box_w = float(width);
        in.box_h = float(height);
        in.pointer_inside = true;
        in.pointer_x = 0.5f * float(width);
        in.pointer_y = 0.5f * float(height);
        in.scale = 1.0f;
        in.target_w = width;
        in.target_h = height;
        in.host_time = time;
        render::SurfaceRuntimeFrame rf;
        runtime.update(in, rf);
        if (rf.reset_state) plan.request_state_clear();
        auto enc = device->create_command_encoder();
        wgpu::CommandEncoder raw = gpu::bridge::encoder(*enc);
        const wgpu::Color clear{0.0, 0.0, 0.0, 0.0};
        plan.render(raw, gpu::bridge::view(target.color_view()), white_raw,
                    rf.uniforms, true, clear);
        device->submit(*enc);
        if (read && out) *out = device->read_pixels(target.color_texture());
    }
};
} // namespace

int main() {
    bamboo::Frame test_frame;
    test_frame.begin(1280.0f, 800.0f, 1);
    bamboo::detail::set_frame(&test_frame);
    using namespace bamboo;
    using namespace bamboo::shadersurface;
    using namespace bamboo::render;

    Theme::set(Theme::dark());
    ShaderSurfaceLibrary& lib = library();
    lib.load();

    // ── New schema fields parsed from the embedded React Bits presets ──────
    const ShaderSurfaceManifest* plasma = lib.find("plasma");
    const ShaderSurfaceManifest* orb = lib.find("orb");
    const ShaderSurfaceManifest* galaxy = lib.find("galaxy");
    const ShaderSurfaceManifest* ripple = lib.find("ripple_grid");
    const ShaderSurfaceManifest* aurora = lib.find("aurora");
    check(plasma && plasma->pointer.spring && near(plasma->pointer.stiffness, 40.0f) &&
              near(plasma->pointer.damping, 11.0f) && plasma->pointer.substeps == 4,
          "plasma declares the 40/11 pointer spring");
    check(plasma && near(float(plasma->time.intro_ms), 1600.0f),
          "plasma time intro parsed");
    check(orb && orb->pointer.spring && near(orb->pointer.stiffness, 70.0f) &&
              near(orb->pointer.damping, 7.0f),
          "orb declares the 70/7 pointer spring");
    check(orb && orb->state_textures.size() == 1 && orb->state_textures[0].name == "orb_state" &&
              orb->state_textures[0].width == 2 && orb->state_textures[0].height == 1 &&
              orb->state_textures[0].format == StateTextureFormat::Rgba16Float &&
              orb->passes.size() == 1 && orb->passes[0].target == "orb_state" &&
              orb->passes[0].vertex_entry == "vs_sim" &&
              orb->passes[0].fragment_entry == "fs_sim",
          "orb state texture + sim pass parsed");
    check(galaxy && galaxy->state_textures.size() == 1 && galaxy->passes.size() == 1 &&
              galaxy->time.intro_ms > 2000.0,
          "galaxy state pass + time parsed");
    check(ripple && ripple->state_textures.size() == 1 &&
              ripple->state_textures[0].width == 13 &&
              ripple->state_textures[0].height == 1 && ripple->passes.size() == 1,
          "ripple_grid 12-ripple + control state texture parsed");
    check(aurora && near(float(aurora->time.intro_ms), 2400.0f) && aurora->passes.empty() &&
              aurora->state_textures.empty(),
          "aurora timing without state passes stays backward compatible");
    check(plasma && plasma->state_textures.empty() && plasma->passes.empty(),
          "plasma remains single-pass with spring pointer");

    // ── Schema validation (runtime parser, same rules as CMake) ────────────
    const std::string base_json = R"({
      "id":"probe","schema":1,"name":"Probe","description":"d","attribution":"a",
      "license":"MIT","entry":{"vertex":"vs_main","fragment":"fs_main"},
      "uniforms":{"k":{"type":"number","default":0.5,"min":0.0,"max":1.0,"slot":0,"component":0}}})";
    const std::string probe_wgsl =
        "fn vs_main() {}\nfn fs_main() {}\nfn vs_sim() {}\nfn fs_sim() {}\n";
    std::string error;
    auto base = parse_manifest(base_json, probe_wgsl, &error);
    check(base.has_value() && base->state_textures.empty() && base->passes.empty() &&
              !base->pointer.spring && near(float(base->time.intro_ms), 0.0f),
          "legacy manifest parses with new fields defaulted");

    const std::string full_json = R"({
      "id":"probe","schema":1,"name":"Probe","description":"d","attribution":"a",
      "license":"MIT",
      "pointer":{"interactive":true,"mode":"spring","stiffness":70,"damping":7,"substeps":4,"ease":0.2},
      "time":{"speed":2.0,"offset":1.5,"intro_ms":1200},
      "state":{"textures":[
        {"name":"sim","format":"rgba16float","filter":"nearest","wrap":"clamp","width":4,"height":2,"init":"zero"},
        {"name":"half","format":"rgba8","filter":"linear","wrap":"repeat","width_scale":0.5,"height_scale":0.25,"init":"one"}]},
      "passes":[{"id":"sim","target":"sim","blend":"additive","clear":false,
                 "entry":{"vertex":"vs_sim","fragment":"fs_sim"}}],
      "entry":{"vertex":"vs_main","fragment":"fs_main"},
      "uniforms":{"k":{"type":"number","default":0.5,"min":0.0,"max":1.0,"slot":0,"component":0}}})";
    auto full = parse_manifest(full_json, probe_wgsl, &error);
    check(full.has_value(), "full extended manifest parses");
    if (full) {
        check(full->pointer.spring && near(full->pointer.stiffness, 70.0f) &&
                  near(full->pointer.damping, 7.0f) && full->pointer.substeps == 4,
              "spring fields parsed");
        check(near(float(full->time.speed), 2.0f) && near(float(full->time.offset), 1.5f) &&
                  near(float(full->time.intro_ms), 1200.0f),
              "time fields parsed");
        check(full->state_textures.size() == 2 &&
                  full->state_textures[0].width == 4 && full->state_textures[0].height == 2 &&
                  full->state_textures[1].width_scale == 0.5f &&
                  full->state_textures[1].init_one &&
                  full->state_textures[1].format == StateTextureFormat::Rgba8Unorm &&
                  full->state_textures[1].filter == StateFilter::Linear &&
                  full->state_textures[1].wrap == StateWrap::Repeat,
              "state texture fields parsed");
        check(full->passes.size() == 1 && full->passes[0].target == "sim" &&
                  full->passes[0].blend == SurfacePassBlend::Additive &&
                  full->passes[0].vertex_entry == "vs_sim" &&
                  full->passes[0].fragment_entry == "fs_sim",
              "state pass fields parsed");
    }
    auto must_fail = [&](std::string json, const char* what, const char* needle = nullptr) {
        // Insert the extra snippet before the closing final "}" of base_json.
        std::string err;
        auto m = parse_manifest(json, probe_wgsl, &err);
        bool ok = !m.has_value() && !err.empty();
        if (ok && needle) ok = err.find(needle) != std::string::npos;
        if (!ok) {
            std::printf("  validation case '%s': parsed=%d err='%s'\n", what,
                        int(m.has_value()), err.c_str());
        }
        check(ok, what);
    };
    std::string probe = base_json;
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","pointer":{"mode":"spring","stiffness":0,"damping":7},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "spring without stiffness rejected", "stiffness");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","pointer":{"mode":"wobble"},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "unknown pointer mode rejected", "pointer.mode");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","time":{"speed":99},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "time.speed out of range rejected", "time.speed");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[
          {"name":"a","width":1,"height":1},{"name":"a","width":1,"height":1}]},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "duplicate state texture rejected", "duplicate state texture");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[{"name":"a","format":"rgb16f","width":1,"height":1}]},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "invalid state format rejected", "format");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[{"name":"a","width":2,"height":2,"width_scale":0.5}]},
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "state mixing fixed size and scale rejected", "width_scale");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[{"name":"a","width":1,"height":1}]},
        "passes":[{"id":"p","target":"missing","entry":{"vertex":"vs_sim","fragment":"fs_sim"}}],
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "pass target must reference a state texture", "target");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[{"name":"a","width":1,"height":1}]},
        "passes":[{"id":"p","target":"a","blend":"multiply","entry":{"vertex":"vs_sim","fragment":"fs_sim"}}],
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "invalid pass blend rejected", "blend");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","state":{"textures":[{"name":"a","width":1,"height":1}]},
        "passes":[{"id":"p","target":"a","entry":{"vertex":"vs_sim","fragment":"fs_missing"}}],
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "pass entry must exist in WGSL", "WGSL lacks entry");
    must_fail(R"({"id":"probe","schema":1,"name":"P","description":"d","attribution":"a",
        "license":"MIT","passes":[{"id":"p","target":"a","entry":{"fragment":"fs_sim"}}],
        "entry":{"vertex":"vs_main","fragment":"fs_main"},
        "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "passes without state rejected", "state");
    (void)probe;

    // ── SurfaceRuntime: pointer spring 40/11 + events/time ─────────────────
    check(plasma && orb && aurora, "embedded manifests exist for runtime tests");
    if (plasma && orb && aurora) {
        std::shared_ptr<ShaderSurfaceState> plasma_state;
        {
            ShaderSurfaceProps p;
            p.preset = "plasma";
            p.width = 320; p.height = 180;
            plasma_state = make_state(p);
        }
        SurfaceRuntime rt;
        rt.configure(plasma, plasma_state->instance_id());
        auto params = packed(plasma_state);
        SurfaceRuntimeFrame frame;
        // First frame outside => pointer rests at normalized center.
        rt.update(make_inputs(plasma, ShaderSurfaceControls{}, params, 0.0), frame);
        check(near(rt.pointer_x(), 0.5f) && near(rt.pointer_y(), 0.5f),
              "spring pointer starts centered when outside");
        // Then pointer enters at x=0.8; spring must move smoothly toward it.
        rt.update(make_inputs(plasma, ShaderSurfaceControls{}, params, 1.0 / 60.0, 320,
                              180, true, 0.8f * 320.0f, 0.5f * 180.0f), frame);
        check(rt.pointer_x() > 0.5f && rt.pointer_x() < 0.8f && rt.velocity_x() > 0.0f,
              "spring moves toward pointer with positive velocity");
        const float x1 = rt.pointer_x();
        rt.update(make_inputs(plasma, ShaderSurfaceControls{}, params, 2.0 / 60.0, 320,
                              180, true, 0.8f * 320.0f, 0.5f * 180.0f), frame);
        check(rt.pointer_x() > x1 && near(frame.uniforms[88], rt.pointer_x()) &&
                  frame.uniforms[94] >= 0.0f && frame.uniforms[109] > 0.0f,
              "spring continues, uniform 88/velocity/dt packed");
        for (int i = 3; i < 180; ++i) {
            rt.update(make_inputs(plasma, ShaderSurfaceControls{}, params, double(i) / 60.0,
                                  320, 180, true, 0.8f * 320.0f, 0.5f * 180.0f),
                      frame);
        }
        check(near(rt.pointer_x(), 0.8f, 0.01f), "spring settles on pointer within 3 s");
        // Pointer leaves: spring target returns to normalized center (Plasma
        // orbit goal 0 == pointer delta 0).
        for (int i = 0; i < 180; ++i) {
            rt.update(make_inputs(plasma, ShaderSurfaceControls{}, params,
                                  3.0 + double(i) / 60.0, 320, 180, false),
                      frame);
        }
        check(near(rt.pointer_x(), 0.5f, 0.01f),
              "spring returns to center when pointer leaves");
        check(rt.pointer_presence() < 0.01f, "presence decays on leave");

        // Events through the public state API.
        ShaderSurfaceProps op;
        op.preset = "orb";
        op.width = 160; op.height = 120;
        op.time_override = 0.0;
        auto orb_state = make_state(op, &error);
        check(orb_state && !orb_state->failed(), "orb state builds");
        if (orb_state) {
            orb_state->click(0.25f, 0.75f, 2.0f);
            orb_state->pointer_down(0.2f, 0.2f);
            orb_state->drag(0.3f, 0.2f);
            orb_state->drag(0.5f, 0.2f);
            orb_state->pointer_up(0.5f, 0.2f);
            orb_state->set_pointer_hint(0.4f, 0.6f, true);
            float hx = 0.0f, hy = 0.0f;
            check(orb_state->pointer_hint(hx, hy) && near(hx, 0.4f) && near(hy, 0.6f),
                  "pointer hint stored");
            SurfaceRuntime ort;
            ort.configure(orb, orb_state->instance_id());
            SurfaceRuntimeInputs in = make_inputs(orb, orb_state->runtime_controls(),
                                                  packed(orb_state), 0.0);
            in.events = orb_state->take_events();
            SurfaceRuntimeFrame of;
            ort.update(in, of);
            check(of.event_kind == 1 && near(of.event_strength, 2.0f) &&
                      near(of.uniforms[98], 2.0f) && near(of.uniforms[99], 1.0f),
                  "click event reaches the uniform block");
            check(near(of.uniforms[100], 0.25f) && near(of.uniforms[101], 0.75f) &&
                      near(of.uniforms[102], 0.0f) && near(of.uniforms[103], 1.0f),
                  "event_state stores click position/age/count");
            check(ort.click_count() == 1 && !ort.dragging() &&
                      near(ort.drag_travel(), 0.3f) && near(ort.drag_x(), 0.5f),
                  "drag travel accumulated and released");
            check(near(of.uniforms[106], 0.0f) && near(of.uniforms[107], 0.3f),
                  "drag uniform fields packed");
            // Next frame: no new event, click ages, dt advances physics.
            ShaderSurfaceControls ctrl = orb_state->runtime_controls();
            ctrl.time_override = 1.0 / 60.0;
            in = make_inputs(orb, ctrl, packed(orb_state), 1.0 / 60.0);
            ort.update(in, of);
            check(of.event_kind == 0 && near(of.event_strength, 0.0f),
                  "event pulse clears on the next frame");
            check(near(of.uniforms[102], 1.0f / 60.0f, 0.002f),
                  "click age advances deterministically");
            orb_state->click(0.5f, 0.5f, 1.0f);
            in.events = orb_state->take_events();
            ctrl.time_override = 2.0 / 60.0;
            in.controls = ctrl;
            ort.update(in, of);
            check(near(of.uniforms[103], 2.0f) && near(of.uniforms[98], 1.0f),
                  "second click increments count and strength");
        }

        // Time override/offset/speed + intro restart + reset generation.
        ShaderSurfaceProps ap;
        ap.preset = "aurora";
        ap.width = 320; ap.height = 180;
        ap.time_override = 2.0;
        ap.time_offset = 1.0;
        ap.time_speed = 0.5f;
        auto aurora_state = make_state(ap, &error);
        check(aurora_state && !aurora_state->failed(), "aurora state builds");
        if (aurora_state) {
            SurfaceRuntime art;
            art.configure(aurora, aurora_state->instance_id());
            SurfaceRuntimeFrame af;
            SurfaceRuntimeInputs in = make_inputs(
                aurora, aurora_state->runtime_controls(), packed(aurora_state), 0.0);
            art.update(in, af);
            check(near(af.uniforms[4], 2.0f) && near(af.uniforms[111], 0.5f),
                  "time override * speed + offset lands in u.time");
            check(near(af.uniforms[110], 2.0f / 2.4f, 0.01f),
                  "intro progress derives from local time / intro_ms");
            aurora_state->set_time_offset(0.0);
            aurora_state->set_time_speed(1.0f);
            aurora_state->set_time_override(5.0);
            in = make_inputs(aurora, aurora_state->runtime_controls(), packed(aurora_state),
                             0.0);
            in.events = aurora_state->take_events();
            art.update(in, af);
            check(near(af.uniforms[4], 5.0f) && near(af.uniforms[110], 1.0f),
                  "time seek reaches 5 s and completes intro");
            aurora_state->restart_intro();
            in.controls = aurora_state->runtime_controls();
            art.update(in, af);
            check(near(af.uniforms[110], 0.0f), "restart_intro resets progress");
            aurora_state->set_time_override(6.2);
            in.controls = aurora_state->runtime_controls();
            art.update(in, af);
            check(near(af.uniforms[110], 1.2f / 2.4f, 0.01f),
                  "intro progresses from the restarted origin");
            const uint64_t reset_before = aurora_state->runtime_controls().reset_generation;
            aurora_state->reset_state();
            check(aurora_state->runtime_controls().reset_generation == reset_before + 1,
                  "reset_state bumps generation");
            in.controls = aurora_state->runtime_controls();
            art.update(in, af);
            check(af.reset_state, "runtime reports a state reset request once");
            in.controls = aurora_state->runtime_controls();
            art.update(in, af);
            check(!af.reset_state, "reset request is consumed");
            // Pause freezes dt/physics while an override still seeks time.
            aurora_state->set_paused(true);
            check(aurora_state->paused() && !aurora_state->animated(),
                  "set_paused freezes animation and reports paused");
            aurora_state->set_time_override(6.4);
            aurora_state->click(0.5f, 0.5f, 1.0f);
            in = make_inputs(aurora, aurora_state->runtime_controls(), packed(aurora_state),
                             0.0);
            in.events = aurora_state->take_events();
            art.update(in, af);
            check(near(af.uniforms[4], 6.4f) && near(af.uniforms[109], 0.0f) &&
                      af.event_kind == 0,
                  "paused frame keeps seek but dt=0 and ignores events");
            aurora_state->set_paused(false);
            in = make_inputs(aurora, aurora_state->runtime_controls(), packed(aurora_state),
                             0.0);
            art.update(in, af);
            check(af.uniforms[109] == 0.0f, "resuming from pause has no time jump");
            aurora_state->set_time_override(6.5);
            in.controls = aurora_state->runtime_controls();
            art.update(in, af);
            check(af.uniforms[109] > 0.0f, "unpaused frames advance dt again");
            // Signature reacts to event/control changes.
            const uint64_t sig0 = aurora_state->content_signature(1.0);
            aurora_state->push_event(SurfaceEvent{SurfaceEventKind::Click, 0.5f, 0.5f, 1.0f, -1.0});
            aurora_state->set_time_offset(0.25);
            check(aurora_state->content_signature(1.0) != sig0,
                  "content signature includes events/time controls");
        }
    }

    // ── GPU state passes + readback for Orb / Galaxy / RippleGrid ──────────
    std::string gpu_error;
    auto device = gpu::Device::create_headless(gpu::GpuLimits{}, &gpu_error);
    if (device && device->valid()) {
        using namespace bamboo::gpu;
        auto cache = device->create_pipeline_cache(32);
        TextureDesc td;
        td.width = 1; td.height = 1; td.format = TextureFormat::RGBA8Unorm;
        td.usage = TextureUsage::TextureBinding | TextureUsage::CopyDst;
        Texture white = device->create_texture(td);
        const std::array<uint8_t, 4> wpx{255, 255, 255, 255};
        device->write_texture(white, wpx, 4, 1, 1);
        TextureView white_view = device->create_view(white);
        const wgpu::TextureView white_raw = bridge::view(white_view);

        // Orb: click adds pulse/echo/kick and changes pixels; click_pulse=0
        // disables it. Deterministic fake clock frames.
        {
            GpuHarness base, clicked;
            check(base.init(*device, *cache, white_raw, "orb") &&
                      clicked.init(*device, *cache, white_raw, "orb"),
                  "orb GPU harness initializes");
            if (base.ok && clicked.ok) {
                const double t0 = 0.5;
                std::vector<uint8_t> p0, p1, p2;
                base.frame(t0, false, 0.5f, 0.5f, true, &p0);
                base.frame(t0 + 5.0 / 60.0, false, 0.5f, 0.5f, true, &p1);
                check(diff_pixels(p0, p1) > 20, "orb animation changes pixels over time");
                clicked.frame(t0, true, 0.5f, 0.5f);
                for (int k = 1; k <= 12; ++k) {
                    base.frame(t0 + double(k) / 60.0, false, 0.5f, 0.5f);
                    clicked.frame(t0 + double(k) / 60.0, false, 0.5f, 0.5f);
                }
                base.frame(t0 + 13.0 / 60.0, false, 0.5f, 0.5f, true, &p1);
                clicked.frame(t0 + 13.0 / 60.0, false, 0.5f, 0.5f, true, &p2);
                check(diff_pixels(p1, p2) > 80,
                      "orb click pulse/echo changes rendered pixels");
                const uint64_t bg_after_warmup = base.plan.bind_groups_created();
                const uint64_t clears_after_warmup = base.plan.state_clears();
                for (int k = 14; k <= 20; ++k)
                    base.frame(t0 + double(k) / 60.0, false, 0.5f, 0.5f);
                check(base.plan.bind_groups_created() == bg_after_warmup,
                      "orb steady-state frames create no new bind groups");
                check(base.plan.state_clears() == clears_after_warmup && clears_after_warmup >= 1,
                      "orb state textures clear once, not every frame");
                check(base.plan.passes_executed() >= 20, "orb sim pass executes each frame");
                base.state->reset_state();
                base.frame(t0 + 21.0 / 60.0, false, 0.5f, 0.5f);
                check(base.plan.state_clears() > clears_after_warmup,
                      "reset_state clears state textures");
            }
            GpuHarness off_base, off_click;
            const std::map<std::string, double, std::less<>> off{{"click_pulse", 0.0}};
            check(off_base.init(*device, *cache, white_raw, "orb", off) &&
                      off_click.init(*device, *cache, white_raw, "orb", off),
                  "orb click_pulse=0 harness initializes");
            if (off_base.ok && off_click.ok) {
                off_base.frame(0.5, false, 0.5f, 0.5f);
                off_click.frame(0.5, true, 0.5f, 0.5f);
                for (int k = 1; k <= 10; ++k) {
                    off_base.frame(0.5 + double(k) / 60.0, false, 0.5f, 0.5f);
                    off_click.frame(0.5 + double(k) / 60.0, false, 0.5f, 0.5f);
                }
                std::vector<uint8_t> a, b;
                off_base.frame(0.5 + 11.0 / 60.0, false, 0.5f, 0.5f, true, &a);
                off_click.frame(0.5 + 11.0 / 60.0, false, 0.5f, 0.5f, true, &b);
                check(diff_pixels(a, b, 2) <= 1,
                      "click_pulse=0 ignores the click deterministically");
            }
        }

        // Deterministic ping-pong feedback: identical frame sequences produce
        // bit-identical pixels across two independent state plans.
        {
            GpuHarness d1, d2;
            check(d1.init(*device, *cache, white_raw, "ripple_grid", {}, 0.1) &&
                      d2.init(*device, *cache, white_raw, "ripple_grid", {}, 0.1),
                  "determinism harness initializes");
            if (d1.ok && d2.ok) {
                for (int k = 0; k < 8; ++k) {
                    const double t = 0.1 + double(k) / 60.0;
                    const bool click = (k == 2);
                    d1.frame(t, click, 0.4f, 0.5f);
                    d2.frame(t, click, 0.4f, 0.5f);
                }
                std::vector<uint8_t> a, b;
                d1.frame(0.1 + 8.0 / 60.0, false, 0.4f, 0.5f, true, &a);
                d2.frame(0.1 + 8.0 / 60.0, false, 0.4f, 0.5f, true, &b);
                check(diff_pixels(a, b, 0) == 0,
                      "state ping-pong simulation is deterministic across runs");
            }
        }

        // Galaxy: clickWarp boost changes pixels; click_warp=0 disables.
        {
            GpuHarness base, clicked;
            check(base.init(*device, *cache, white_raw, "galaxy", {}, 0.2) &&
                      clicked.init(*device, *cache, white_raw, "galaxy", {}, 0.2),
                  "galaxy GPU harness initializes");
            if (base.ok && clicked.ok) {
                base.frame(0.2, false, 0.5f, 0.5f);
                clicked.frame(0.2, true, 0.5f, 0.5f);
                for (int k = 1; k <= 16; ++k) {
                    base.frame(0.2 + double(k) / 60.0, false, 0.5f, 0.5f);
                    clicked.frame(0.2 + double(k) / 60.0, false, 0.5f, 0.5f);
                }
                std::vector<uint8_t> a, b;
                base.frame(0.2 + 17.0 / 60.0, false, 0.5f, 0.5f, true, &a);
                clicked.frame(0.2 + 17.0 / 60.0, false, 0.5f, 0.5f, true, &b);
                check(diff_pixels(a, b) > 20, "galaxy clickWarp changes rendered pixels");
                check(base.plan.passes_executed() >= 18, "galaxy sim pass executes");
            }
            GpuHarness off_base, off_click;
            const std::map<std::string, double, std::less<>> off{{"click_warp", 0.0}};
            check(off_base.init(*device, *cache, white_raw, "galaxy", off, 0.2) &&
                      off_click.init(*device, *cache, white_raw, "galaxy", off, 0.2),
                  "galaxy click_warp=0 harness initializes");
            if (off_base.ok && off_click.ok) {
                off_base.frame(0.2, false, 0.5f, 0.5f);
                off_click.frame(0.2, true, 0.5f, 0.5f);
                for (int k = 1; k <= 10; ++k) {
                    off_base.frame(0.2 + double(k) / 60.0, false, 0.5f, 0.5f);
                    off_click.frame(0.2 + double(k) / 60.0, false, 0.5f, 0.5f);
                }
                std::vector<uint8_t> a, b;
                off_base.frame(0.2 + 11.0 / 60.0, false, 0.5f, 0.5f, true, &a);
                off_click.frame(0.2 + 11.0 / 60.0, false, 0.5f, 0.5f, true, &b);
                check(diff_pixels(a, b, 2) <= 1,
                      "click_warp=0 ignores the click deterministically");
            }
        }

        // RippleGrid: persistent click ripple; with auto/intro disabled it
        // expires after 9/ripple_speed seconds and the frame matches baseline.
        {
            const std::map<std::string, double, std::less<>> off{
                {"auto_ripple", 0.0}, {"intro", 0.0}, {"ripple_speed", 4.0}};
            GpuHarness base, clicked;
            check(base.init(*device, *cache, white_raw, "ripple_grid", off, 0.1) &&
                      clicked.init(*device, *cache, white_raw, "ripple_grid", off, 0.1),
                  "ripple_grid GPU harness initializes");
            if (base.ok && clicked.ok) {
                base.frame(0.1, false, 0.5f, 0.5f);
                clicked.frame(0.1, true, 0.32f, 0.45f);
                for (int k = 1; k <= 8; ++k) {
                    base.frame(0.1 + double(k) * 0.02, false, 0.5f, 0.5f);
                    clicked.frame(0.1 + double(k) * 0.02, false, 0.5f, 0.5f);
                }
                std::vector<uint8_t> a, b;
                base.frame(0.1 + 9 * 0.02, false, 0.5f, 0.5f, true, &a);
                clicked.frame(0.1 + 9 * 0.02, false, 0.5f, 0.5f, true, &b);
                check(diff_pixels(a, b) > 15,
                      "ripple_grid click ripple persists across frames");
                // Advance past lifetime 9 / 4 = 2.25 s (dt clamped 0.05).
                const double end_time = 0.1 + 2.6;
                double t = 0.1 + 9 * 0.02;
                while (t < end_time) {
                    t = std::min(end_time, t + 0.05);
                    base.frame(t, false, 0.5f, 0.5f);
                    clicked.frame(t, false, 0.5f, 0.5f);
                }
                base.frame(end_time, false, 0.5f, 0.5f, true, &a);
                clicked.frame(end_time, false, 0.5f, 0.5f, true, &b);
                check(diff_pixels(a, b, 2) <= 1,
                      "ripple_grid click ripple expires after its lifetime");
                check(base.plan.passes_executed() > 20, "ripple_grid sim pass executes");
            }
        }
    } else {
        std::printf("SKIP state GPU tests: %s\n", gpu_error.c_str());
    }

    if (g_failures == 0) {
        std::printf("shader surface state tests: all checks passed\n");
        return 0;
    }
    std::printf("shader surface state tests: %d failure(s)\n", g_failures);
    bamboo::detail::set_frame(nullptr);
    return 1;
}
