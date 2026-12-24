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

// Data-driven post-process effect tests: embedded manifests/passes, schema
// validation errors, uniform packing/clamping, PostEffectChain ping-pong plan,
// Element effects API integration and GPU compilation of every pass WGSL.

#include <bamboo/components/effects/EffectsApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/effects/PostEffectChain.hpp>
#include <bamboo/effects/PostEffectLibrary.hpp>
#include <bamboo/gpu/Device.hpp>

#include <cmath>
#include <cstdio>
#include <string>

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
} // namespace

int main() {
    bamboo::Frame test_frame;
    test_frame.begin(1280.0f, 800.0f, 1);
    bamboo::detail::set_frame(&test_frame);
    using namespace bamboo;
    using namespace bamboo::effects;

    PostEffectLibrary& lib = library();
    lib.load();
    check(lib.size() >= 3, "at least three post effects embedded");
    check(lib.find("crt") && lib.find("dither") && lib.find("bloom"),
          "crt, dither and bloom presets exist");
    for (const PostEffectManifest* fx : lib.effects()) {
        check(fx->valid, "embedded effect valid");
        check(!fx->passes.empty(), "effect has at least one pass");
        check(!fx->uniforms.empty(), "effect declares uniforms");
        check(!fx->description.empty() && !fx->attribution.empty() && !fx->license.empty(),
              "effect carries description/attribution/license");
        check(fx->resolution_scale >= 0.125f && fx->resolution_scale <= 4.0f,
              "effect resolution_scale in range");
    }
    if (const PostEffectManifest* bloom = lib.find("bloom")) {
        check(bloom->passes.size() == 3, "bloom has three chained passes");
    }
    if (const PostEffectManifest* crt = lib.find("crt")) {
        check(crt->find_uniform("scanline_intensity") != nullptr &&
                  crt->find_uniform("curvature") != nullptr,
              "crt uniform schema parsed");
    }

    // ── Schema validation ──────────────────────────────────────────────────
    std::string error;
    const std::string pass_wgsl = "fn vs_main() {}\nfn fs_main() {}\n";
    const std::vector<EffectSourceFile> sources = {{"p.wgsl", pass_wgsl}};
    const std::string valid_json = R"({
      "id":"probe","schema":1,"name":"Probe","description":"d","attribution":"a",
      "license":"MIT","resolution_scale":0.5,
      "passes":[{"shader":"p.wgsl"}],
      "uniforms":{"k":{"type":"number","default":0.5,"min":0,"max":1,"slot":0,"component":0},
                  "c":{"type":"color","default":"#ffffff","slot":1,"component":0}}})";
    auto parsed = parse_post_effect_manifest(valid_json, sources, &error);
    check(parsed && parsed->passes.size() == 1 && parsed->default_params[0][0] == 0.5f,
          "valid effect manifest parses");
    auto must_fail = [&](std::string_view body, const char* what) {
        std::string err;
        auto m = parse_post_effect_manifest(body, sources, &err);
        check(!m.has_value() && !err.empty(), what);
    };
    must_fail(R"({"id":"p","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","passes":[],"uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "empty passes rejected");
    must_fail(R"({"id":"p","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","passes":[{"shader":"missing.wgsl"}],
                  "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0}}})",
              "missing pass shader rejected");
    must_fail(R"({"id":"p","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","passes":[{"shader":"p.wgsl"}],
                  "uniforms":{"k":{"type":"number","default":0,"slot":0,"component":0},
                              "j":{"type":"color","default":"#fff","slot":0,"component":0}}})",
              "overlapping color/number slot rejected");

    // ── Uniform packing / clamping / API integration ──────────────────────
    std::string make_error;
    Effect fx = make_post_effect("crt", {{"scanline_intensity", 9.0}, {"flicker", 0.02}},
                                 {});
    check(fx.kind == EffectKind::CustomPost && fx.post_effect_id == "crt",
          "make_post_effect sets CustomPost kind and id");
    check(fx.enabled(), "custom post effect reports enabled");
    if (const PostEffectManifest* crt = lib.find("crt")) {
        const PostUniformSpec* si = crt->find_uniform("scanline_intensity");
        check(si && near(fx.post_params[si->slot * 4 + si->component], 1.0f),
              "number override is clamped to manifest max");
    }
    Effect bad_fx = make_post_effect("nope", {}, {}, &make_error);
    check(bad_fx.kind == EffectKind::None && !make_error.empty(),
          "unknown effect id fails cleanly");
    make_error.clear();
    Effect bad_uniform = make_post_effect("crt", {{"bogus", 1.0}}, {}, &make_error);
    check(bad_uniform.kind == EffectKind::None && !make_error.empty(),
          "unknown uniform rejected");

    Element el = div();
    effects::post_process(el, "dither", {{"levels", 4.0}}, {{"color_b", "primary"}});
    const Effect& applied = el.style().effect;
    check(applied.kind == EffectKind::CustomPost && applied.post_effect_id == "dither",
          "Element effect API stores custom post effect");
    Effect mixed = mix(Effect{}, fx, 0.5f);
    check(mixed.kind == EffectKind::CustomPost, "mix() ramps CustomPost in");
    check(mix(Effect{}, fx, 0.0f).kind == EffectKind::None, "mix() At 0 keeps None");

    // ── Chain plan ─────────────────────────────────────────────────────────
    PostEffectChain chain;
    check(chain.add("crt", &error) && chain.add("dither", &error),
          "chain adds effects");
    check(chain.size() == 2 && chain.pass_count() == 2, "chain pass count");
    check(chain.set_number(0, "curvature", 0.2, &error), "chain number override");
    check(chain.set_color(1, "color_b", "#ff00ff", &error), "chain color override");
    check(!chain.set_number(0, "missing", 1.0, &error), "chain unknown uniform rejected");
    check(!chain.add("missing", &error), "chain unknown effect rejected");
    chain.clear();
    chain.add("crt");
    chain.add("dither");
    chain.add("bloom");
    check(chain.pass_count() == 5, "chained pass total (1+1+3)");
    const auto plan = chain.plan();
    check(plan.size() == 5 && plan.back().writes_target &&
              !plan.front().writes_target,
          "ping-pong plan marks only the final pass as target writer");
    check(plan.front().reads_original, "passes may sample the original input");

    // ── Component registry custom kind (syntax path) ───────────────────────
    check(!applied.post_effect_id.empty(), "post effect id persisted");

    // ── GPU compilation of every embedded pass ─────────────────────────────
    std::string gpu_error;
    auto device = bamboo::gpu::Device::create_headless(bamboo::gpu::GpuLimits{}, &gpu_error);
    if (device && device->valid()) {
        for (const PostEffectManifest* manifest : lib.effects()) {
            for (const PostEffectPass& pass : manifest->passes) {
                bamboo::gpu::ShaderDesc sd;
                sd.label = "effect:" + manifest->id;
                sd.wgsl = pass.wgsl;
                auto module = device->compile_shader(sd);
                if (!module.valid()) {
                    std::printf("FAIL: effect '%s' pass '%s': %s\n", manifest->id.c_str(),
                                pass.file_name.c_str(), module.diagnostics().c_str());
                    ++g_failures;
                }
            }
        }
    } else {
        std::printf("SKIP GPU effect compile: %s\n", gpu_error.c_str());
    }

    if (g_failures == 0) {
        std::printf("gpu effects tests: all checks passed\n");
        return 0;
    }
    std::printf("gpu effects tests: %d failure(s)\n", g_failures);
    bamboo::detail::set_frame(nullptr);
    return 1;
}
