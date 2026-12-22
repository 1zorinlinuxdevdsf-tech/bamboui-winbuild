// Shader surface tests: embedded presets/manifests, schema validation errors,
// uniform resolution/clamping, content signatures, component integration and
// GPU compilation of every preset WGSL.

#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/gpu/Device.hpp>
#include <bamboo/ui/theme.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <bamboo/core/frame.hpp>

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
    check(lib.size() >= 7, "at least seven surface presets are embedded");
    check(lib.find("aurora") != nullptr, "aurora preset exists");
    check(lib.find("plasma") != nullptr, "plasma preset exists");
    check(lib.find("waves") != nullptr, "waves preset exists");
    check(lib.find("dot_grid") != nullptr, "dot_grid preset exists");
    check(lib.find("particles") != nullptr, "particles preset exists");
    check(lib.find("metaballs") != nullptr, "metaballs preset exists");
    check(lib.find("spotlight") != nullptr, "spotlight preset exists");
    for (const ShaderSurfaceManifest* preset : lib.presets()) {
        check(preset->valid, "embedded preset is valid");
        check(!preset->description.empty(), "preset has a description");
        check(!preset->attribution.empty() && !preset->license.empty(),
              "preset carries attribution and license");
        check(preset->resolution_scale >= 0.125f && preset->resolution_scale <= 4.0f,
              "preset resolution_scale in range");
        check(!preset->uniforms.empty(), "preset has uniforms");
        check(!preset->wgsl.empty(), "preset embeds WGSL");
    }

    // ── Runtime schema validation (same contract as CMake) ────────────────
    const std::string valid_json = R"({
      "id":"probe","schema":1,"name":"Probe","description":"d",
      "attribution":"a","license":"MIT","resolution_scale":0.5,"paint_hz":30,
      "entry":{"vertex":"vs_main","fragment":"fs_main"},
      "uniforms":{
        "k":{"type":"number","default":0.5,"min":0.0,"max":2.0,"slot":0,"component":0},
        "col":{"type":"color","default":"#ff0000","slot":1,"component":0}
      }})";
    const std::string valid_wgsl = "fn vs_main() {}\nfn fs_main() {}\n";
    std::string error;
    auto parsed = parse_manifest(valid_json, valid_wgsl, &error);
    check(parsed.has_value(), "valid manifest parses");
    if (parsed) {
        check(parsed->id == "probe" && parsed->paint_hz == 30.0f &&
                  parsed->resolution_scale == 0.5f,
              "manifest fields parsed");
        check(parsed->default_params[0][0] == 0.5f, "numeric default packed");
        check(parsed->default_params[1][0] == 1.0f &&
                  parsed->default_params[1][1] == 0.0f &&
                  parsed->default_params[1][2] == 0.0f,
              "color default packed to normalized RGB");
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
    props.colors["color_a"] = "primary";
    auto state = make_state(props, &error);
    check(state && !state->failed(), "state builds from props");
    if (state) {
        check(state->paint_hz() == 30.0f, "paint_hz override applied");
        check(state->resolution_scale() == 0.5f, "manifest resolution_scale used");
        check(state->params()[1][0] == primary.r / 255.0f ||
                  std::fabs(state->params()[1][0] - float(primary.r) / 255.0f) < 0.01f,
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
    check(parse_params_json("{\"speed\":1.5,\"color_a\":\"#112233\"}", parsed_params, &error),
          "params JSON parses");
    check(parsed_params.numbers.at("speed") == 1.5 &&
              parsed_params.colors.at("color_a") == "#112233",
          "params values land in typed maps");
    check(!parse_params_json("[1,2]", parsed_params, &error), "non-object params rejected");

    // ── Component build ────────────────────────────────────────────────────
    Element el = build(props);
    check(el.valid(), "component build returns a node");
    const Node& node = detail::frame().node(el.id());
    check(std::fabs(node.rect.w - 0.0f) < 1e-3f || node.style.width.value == 400.0f,
          "element width set from props");
    check(node.style.width.value == 400.0f && node.style.height.value == 220.0f,
          "element size from props");
    check(node.custom_paint && node.custom_paint->kind() == CustomPaintKind::ShaderSurface,
          "surface state attached to node");

    // ── All embedded presets compile on the GPU when available ─────────────
    std::string gpu_error;
    auto device = bamboo::gpu::Device::create_headless(bamboo::gpu::GpuLimits{}, &gpu_error);
    if (device && device->valid()) {
        for (const ShaderSurfaceManifest* preset : lib.presets()) {
            bamboo::gpu::ShaderDesc sd;
            sd.label = "preset:" + preset->id;
            sd.wgsl = preset->wgsl;
            auto module = device->compile_shader(sd);
            if (!module.valid()) {
                std::printf("FAIL: preset '%s' WGSL: %s\n", preset->id.c_str(),
                            module.diagnostics().c_str());
                ++g_failures;
            }
        }
    } else {
        std::printf("SKIP GPU shader compile: %s\n", gpu_error.c_str());
    }

    if (g_failures == 0) {
        std::printf("shader surface tests: all checks passed\n");
        return 0;
    }
    std::printf("shader surface tests: %d failure(s)\n", g_failures);
    bamboo::detail::set_frame(nullptr);
    return 1;
}
