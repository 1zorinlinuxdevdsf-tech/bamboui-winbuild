// Shader surface tests: embedded React Bits 1:1 presets/manifests, schema
// validation errors, uniform resolution/clamping, pointer/alpha metadata,
// GPU compilation and headless offscreen render + readback for every preset.

#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <bamboo/ui/theme.hpp>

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
} // namespace

int main() {
    bamboo::Frame test_frame;
    test_frame.begin(1280.0f, 800.0f, 1);
    bamboo::detail::set_frame(&test_frame);
    using namespace bamboo;
    using namespace bamboo::shadersurface;

    Theme::set(Theme::dark());
    ShaderSurfaceLibrary& lib = library();
    lib.load();
    check(lib.size() >= 5, "at least five WGSL surface presets are embedded");
    for (const char* id : {"aurora", "plasma", "orb", "galaxy", "ripple_grid"}) {
        check(lib.find(id) != nullptr, "React Bits WGSL preset exists");
    }
    for (const char* removed : {"metaballs", "spotlight", "dot_grid", "particles", "waves"}) {
        check(lib.find(removed) == nullptr, "old approximate surface preset removed");
    }
    for (const ShaderSurfaceManifest* preset : lib.presets()) {
        check(preset->valid, "embedded preset is valid");
        check(!preset->description.empty(), "preset has a description");
        check(!preset->attribution.empty() && !preset->license.empty(),
              "preset carries attribution and license");
        check(preset->attribution.find("React Bits") != std::string::npos,
              "preset attribution cites React Bits");
        check(preset->license.find("Commons Clause") != std::string::npos &&
                  preset->license.find("David Haz") != std::string::npos,
              "preset license is MIT + Commons Clause, David Haz");
        check(preset->premultiplied, "React Bits preset declares premultiplied alpha");
        check(preset->pointer_interaction, "React Bits preset declares pointer interaction");
        check(preset->resolution_scale >= 0.125f && preset->resolution_scale <= 4.0f,
              "preset resolution_scale in range");
        check(!preset->uniforms.empty(), "preset has uniforms");
        check(!preset->wgsl.empty(), "preset embeds WGSL");
        check(preset->wgsl.find("params: array<vec4<f32>, 16>") != std::string::npos,
              "preset uses the 16-slot uniform contract");
        check(preset->wgsl.find("pointer_smooth: vec4<f32>") != std::string::npos,
              "preset uses the pointer_smooth uniform");
    }

    // Real React Bits defaults are stored in the preset manifests.
    const ShaderSurfaceManifest* aurora = lib.find("aurora");
    check(aurora != nullptr, "aurora preset exists");
    if (aurora) {
        auto approx = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
        const UniformSpec* s1 = aurora->find_uniform("color_stop_1");
        const UniformSpec* s2 = aurora->find_uniform("color_stop_2");
        const UniformSpec* amp = aurora->find_uniform("amplitude");
        const UniformSpec* blend = aurora->find_uniform("blend");
        const UniformSpec* wh = aurora->find_uniform("wave_height");
        const UniformSpec* glow = aurora->find_uniform("glow");
        check(s1 && s1->default_color == "#5227FF" && s2 && s2->default_color == "#7cff67",
              "aurora defaults match React Bits colorStops");
        check(amp && approx(amp->default_number, 1.0f) && blend && approx(blend->default_number, 0.5f) &&
                  wh && approx(wh->default_number, 0.45f) && glow && approx(glow->default_number, 0.6f),
              "aurora numeric defaults match React Bits");
        check(aurora->pointer_ease > 0.5f && aurora->pointer_enter_ease > 0.8f,
              "aurora pointer easing constants parsed");
    }
    const ShaderSurfaceManifest* plasma = lib.find("plasma");
    if (plasma) {
        const UniformSpec* c = plasma->find_uniform("color");
        const UniformSpec* soft = plasma->find_uniform("softness");
        check(c && c->default_color == "#a6a3b8" && soft && std::fabs(soft->default_number - 0.5f) < 0.01f,
              "plasma defaults match React Bits");
    }
    const ShaderSurfaceManifest* orb = lib.find("orb");
    if (orb) {
        const UniformSpec* c1 = orb->find_uniform("color_1");
        const UniformSpec* c2 = orb->find_uniform("color_2");
        const UniformSpec* c3 = orb->find_uniform("color_3");
        check(c1 && c1->default_color == "#9c43fe" && c2 && c2->default_color == "#4cc2e9" &&
                  c3 && c3->default_color == "#101499",
              "orb defaults match React Bits colors");
    }
    const ShaderSurfaceManifest* galaxy = lib.find("galaxy");
    if (galaxy) {
        const UniformSpec* hue = galaxy->find_uniform("hue_shift");
        const UniformSpec* layers = galaxy->find_uniform("layers");
        check(hue && std::fabs(hue->default_number - 140.0f) < 0.1f && layers &&
                  std::fabs(layers->default_number - 4.0f) < 0.1f,
              "galaxy defaults match React Bits");
    }
    const ShaderSurfaceManifest* ripple = lib.find("ripple_grid");
    if (ripple) {
        const UniformSpec* cell = ripple->find_uniform("cell_size");
        const UniformSpec* fade = ripple->find_uniform("fade");
        check(cell && std::fabs(cell->default_number - 48.0f) < 0.1f && fade &&
                  std::fabs(fade->default_number - 0.5f) < 0.01f,
              "ripple_grid defaults match React Bits");
    }

    // ── Runtime schema validation (same contract as CMake) ────────────────
    const std::string valid_json = R"({
      "id":"probe","schema":1,"name":"Probe","description":"d",
      "attribution":"a","license":"MIT","resolution_scale":0.5,"paint_hz":30,
      "alpha_mode":"premultiplied",
      "pointer":{"interactive":true,"ease":0.25,"enter_ease":0.3,"leave_ease":0.4},
      "entry":{"vertex":"vs_main","fragment":"fs_main"},
      "uniforms":{
        "k":{"type":"number","default":0.5,"min":0.0,"max":2.0,"slot":0,"component":0},
        "col":{"type":"color","default":"#ff0000","slot":1,"component":0},
        "s":{"type":"number","default":1.0,"slot":15,"component":3}
      }})";
    const std::string valid_wgsl = "fn vs_main() {}\nfn fs_main() {}\n";
    std::string error;
    auto parsed = parse_manifest(valid_json, valid_wgsl, &error);
    check(parsed.has_value(), "valid manifest parses");
    if (parsed) {
        check(parsed->id == "probe" && parsed->paint_hz == 30.0f &&
                  parsed->resolution_scale == 0.5f,
              "manifest fields parsed");
        check(parsed->premultiplied && parsed->pointer_interaction &&
                  std::fabs(parsed->pointer_ease - 0.25f) < 1e-4f &&
                  std::fabs(parsed->pointer_enter_ease - 0.3f) < 1e-4f &&
                  std::fabs(parsed->pointer_leave_ease - 0.4f) < 1e-4f,
              "alpha_mode and pointer block parsed");
        check(parsed->default_params[0][0] == 0.5f, "numeric default packed");
        check(parsed->default_params[1][0] == 1.0f &&
                  parsed->default_params[1][1] == 0.0f &&
                  parsed->default_params[1][2] == 0.0f,
              "color default packed to normalized RGB");
        check(parsed->default_params[15][3] == 1.0f, "slot 15/component 3 accepted");
        check(parsed->find_uniform("k") && parsed->find_uniform("col") &&
                  !parsed->find_uniform("missing"),
              "uniform lookup");
    }
    auto must_fail = [&](std::string_view body, std::string_view wgsl, const char* what) {
        std::string err;
        auto m = parse_manifest(body, wgsl, &err);
        check(!m.has_value() && !err.empty(), what);
    };
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","license":"MIT",
                  "entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"k":{"type":"number","default":1,"slot":0,"component":0}}})",
              valid_wgsl, "missing attribution rejected");
    must_fail(R"({"id":"probe","schema":2,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"k":{"type":"number","default":1,"slot":0,"component":0}}})",
              valid_wgsl, "unsupported schema rejected");
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{
                    "a":{"type":"number","default":1,"slot":0,"component":0},
                    "b":{"type":"number","default":2,"slot":0,"component":0}}})",
              valid_wgsl, "overlapping uniform slot/component rejected");
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"c":{"type":"color","default":"not-a-color","slot":0,"component":0}}})",
              valid_wgsl, "invalid color default rejected");
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","alpha_mode":"additive",
                  "entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"k":{"type":"number","default":1,"slot":0,"component":0}}})",
              valid_wgsl, "invalid alpha_mode rejected");
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","pointer":{"interactive":true,"ease":-1},
                  "entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"k":{"type":"number","default":1,"slot":0,"component":0}}})",
              valid_wgsl, "negative pointer ease rejected");
    must_fail(R"({"id":"probe","schema":1,"name":"n","description":"d","attribution":"a",
                  "license":"MIT","entry":{"vertex":"vs_main","fragment":"fs_main"},
                  "uniforms":{"k":{"type":"number","default":1,"slot":16,"component":0}}})",
              valid_wgsl, "slot above 15 rejected");
    must_fail(valid_json, "fn vs_main() {}\n", "missing fragment entry function rejected");
    std::array<float, 4> col{};
    check(!parse_hex_color("#xyz", col), "invalid hex color rejected");
    check(parse_hex_color("#ff8000", col) && std::fabs(col[0] - 1.0f) < 1e-4f &&
              std::fabs(col[1] - 0.5f) < 0.01f && col[3] == 1.0f,
          "hex color parsing");
    check(resolve_color_text("primary", col), "theme token color resolves");
    const Color primary = Theme::current().primary;
    check(std::fabs(col[0] - float(primary.r) / 255.0f) < 0.01f,
          "theme token resolves to the current theme");

    // ── Props/state resolution ─────────────────────────────────────────────
    ShaderSurfaceProps props;
    props.preset = "aurora";
    props.width = 400.0f;
    props.height = 220.0f;
    props.radius = 14.0f;
    props.opacity = 0.75f;
    props.paint_hz = 30.0f;
    props.numbers["speed"] = 99.0;
    props.colors["color_stop_1"] = "primary";
    auto state = make_state(props, &error);
    check(state && !state->failed(), "state builds from props");
    if (state) {
        check(state->paint_hz() == 30.0f, "paint_hz override applied");
        check(std::fabs(state->resolution_scale() - 0.75f) < 1e-3f, "manifest resolution_scale used");
        check(state->uses_pointer(), "pointer metadata marks the surface pointer-aware");
        check(state->params()[0][0] == primary.r / 255.0f ||
                  std::fabs(state->params()[0][0] - float(primary.r) / 255.0f) < 0.01f,
              "color override resolved to theme token");
        const uint64_t s0 = state->content_signature(0.0);
        const uint64_t s1 = state->content_signature(0.05);
        check(s0 != s1, "animated surface signature changes per tick");
        const uint64_t s2 = state->content_signature(0.05);
        check(s1 == s2, "signature is stable within the same tick");
    }
    auto missing = make_state(ShaderSurfaceProps{.preset = "does_not_exist"}, &error);
    check(missing && missing->failed() && !missing->error().empty(),
          "unknown preset reports a controlled failure");
    ShaderSurfaceProps unknown_param;
    unknown_param.preset = "aurora";
    unknown_param.numbers["nope"] = 1.0;
    auto bad_state = make_state(unknown_param, &error);
    check(bad_state && bad_state->failed(), "unknown uniform name is rejected");

    ShaderSurfaceProps parsed_params;
    check(parse_params_json("{\"speed\":1.5,\"color_stop_1\":\"#112233\"}", parsed_params, &error),
          "params JSON parses");
    check(parsed_params.numbers.at("speed") == 1.5 &&
              parsed_params.colors.at("color_stop_1") == "#112233",
          "params values land in typed maps");
    check(!parse_params_json("[1,2]", parsed_params, &error), "non-object params rejected");

    // ── Component build ────────────────────────────────────────────────────
    Element el = build(props);
    check(el.valid(), "component build returns a node");
    const Node& node = detail::frame().node(el.id());
    check(node.style.width.value == 400.0f && node.style.height.value == 220.0f,
          "element size from props");
    check(node.custom_paint && node.custom_paint->kind() == CustomPaintKind::ShaderSurface,
          "surface state attached to node");

    // ── All embedded presets compile + render headless on the GPU ─────────
    std::string gpu_error;
    auto device = bamboo::gpu::Device::create_headless(bamboo::gpu::GpuLimits{}, &gpu_error);
    if (device && device->valid()) {
        using namespace bamboo::gpu;
        BindGroupLayoutDesc ld;
        ld.label = "surface test layout";
        ld.entries = {
            {0, ShaderStage::Vertex | ShaderStage::Fragment,
             BindGroupLayoutEntry::Kind::UniformBuffer, 368, false, true},
            {1, ShaderStage::Fragment, BindGroupLayoutEntry::Kind::Texture, 0, false, true},
            {2, ShaderStage::Fragment, BindGroupLayoutEntry::Kind::Sampler, 0, false, true},
        };
        BindGroupLayout layout = device->create_bind_group_layout(ld);
        TextureDesc td;
        td.width = 1; td.height = 1; td.format = TextureFormat::RGBA8Unorm;
        td.usage = TextureUsage::TextureBinding | TextureUsage::CopyDst;
        Texture white = device->create_texture(td);
        const std::array<uint8_t, 4> px{255, 255, 255, 255};
        device->write_texture(white, px, 4, 1, 1);
        TextureView white_view = device->create_view(white);
        Sampler sampler = device->create_sampler(SamplerDesc{});

        for (const ShaderSurfaceManifest* preset : lib.presets()) {
            ShaderDesc sd;
            sd.label = "preset:" + preset->id;
            sd.wgsl = preset->wgsl;
            auto module = device->compile_shader(sd);
            if (!module.valid()) {
                std::printf("FAIL: preset '%s' WGSL: %s\n", preset->id.c_str(),
                            module.diagnostics().c_str());
                ++g_failures;
                continue;
            }
            PipelineDesc pd;
            pd.label = "preset:" + preset->id;
            pd.shader = module;
            pd.layouts = {layout};
            pd.color_format = TextureFormat::RGBA8Unorm;
            pd.blend = BlendMode::None;
            Pipeline pipe = device->create_pipeline_cache(8)->get_or_create(pd);
            if (!pipe.valid()) {
                std::printf("FAIL: preset '%s' pipeline: %s\n", preset->id.c_str(),
                            pipe.diagnostics().c_str());
                ++g_failures;
                continue;
            }
            BufferDesc ub;
            ub.size = 368;
            ub.usage = BufferUsage::Uniform | BufferUsage::CopyDst;
            Buffer uniform = device->create_buffer(ub);
            std::array<float, 92> data{};
            const uint32_t w = 96, h = 96;
            data[0] = float(w); data[1] = float(h);
            data[2] = float(w); data[3] = float(h);
            data[4] = 1.4f; data[5] = 1.0f;
            data[6] = -10000.0f; data[7] = -10000.0f;
            for (int i = 0; i < 4; ++i) {
                data[8 + i * 4 + 0] = 0.04f; data[8 + i * 4 + 1] = 0.05f;
                data[8 + i * 4 + 2] = 0.07f; data[8 + i * 4 + 3] = 1.0f;
            }
            for (int s = 0; s < 16; ++s)
                for (int c = 0; c < 4; ++c)
                    data[24 + s * 4 + c] = preset->default_params[s][c];
            data[88] = 0.5f; data[89] = 0.5f; data[90] = 0.0f; data[91] = 0.0f;
            device->write_buffer(uniform, 0,
                                 std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(data.data()),
                                                          data.size() * sizeof(float)));
            BindGroupEntry entries[3]{};
            entries[0].binding = 0; entries[0].kind = BindGroupEntry::Kind::Buffer;
            entries[0].buffer = uniform; entries[0].size = 368;
            entries[1].binding = 1; entries[1].kind = BindGroupEntry::Kind::Texture;
            entries[1].view = white_view;
            entries[2].binding = 2; entries[2].kind = BindGroupEntry::Kind::Sampler;
            entries[2].sampler = sampler;
            BindGroup bg = device->create_bind_group(layout, entries);
            if (!bg.valid()) {
                std::printf("FAIL: preset '%s' bind group\n", preset->id.c_str());
                ++g_failures;
                continue;
            }
            OffscreenTarget target =
                device->create_offscreen_target(w, h, TextureFormat::RGBA8Unorm, false);
            auto encoder = device->create_command_encoder();
            RenderPassDesc rp;
            rp.color_load = LoadOp::Clear;
            rp.clear = {0.0f, 0.0f, 0.0f, 0.0f};
            RenderPass pass = encoder->begin_render_pass(target, rp);
            pass.set_pipeline(pipe);
            pass.set_bind_group(0, bg);
            pass.draw(3);
            pass.end();
            device->submit(*encoder);
            std::vector<uint8_t> pixels = device->read_pixels(target.color_texture());
            int opaque = 0;
            int colors = 0;
            uint32_t first = 0;
            bool varied = false;
            for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
                const uint32_t v = uint32_t(pixels[i]) | (uint32_t(pixels[i + 1]) << 8) |
                                   (uint32_t(pixels[i + 2]) << 16) |
                                   (uint32_t(pixels[i + 3]) << 24);
                if (pixels[i + 3] > 8) ++opaque;
                if (colors == 0) { first = v; colors = 1; }
                else if (v != first) varied = true;
            }
            if (opaque < 20 || !varied) {
                std::printf("FAIL: preset '%s' rendered empty/flat (%d opaque, varied=%d)\n",
                            preset->id.c_str(), opaque, int(varied));
                ++g_failures;
            }
        }
    } else {
        std::printf("SKIP GPU shader compile/render: %s\n", gpu_error.c_str());
    }

    if (g_failures == 0) {
        std::printf("shader surface tests: all checks passed\n");
        return 0;
    }
    std::printf("shader surface tests: %d failure(s)\n", g_failures);
    bamboo::detail::set_frame(nullptr);
    return 1;
}
