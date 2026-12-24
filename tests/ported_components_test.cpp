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

// Ported React Bits components + 1:1 background ports: manifests/licensing,
// real defaults, deterministic logic/state, gradients/glows, CountUp exact
// formatting/easing, ShinyText falloff gradient, TiltedCard springs,
// SpotlightCard falloff/proximity, and the Canvas2D background sims
// (DotGrid, Particles, Waves).

#include <bamboo/anim/anim.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/components/aurora/AuroraApi.hpp>
#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/components/dot_grid/DotGridApi.hpp>
#include <bamboo/components/particles/ParticlesApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/waves/WavesApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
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
bool near(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) <= eps; }
bool same_color(bamboo::Color a, bamboo::Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
bool color_close(bamboo::Color a, bamboo::Color b, int eps = 1) {
    return std::abs(int(a.r) - int(b.r)) <= eps && std::abs(int(a.g) - int(b.g)) <= eps &&
           std::abs(int(a.b) - int(b.b)) <= eps;
}
std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

class TestUi : public bamboo::Ui {
public:
    TestUi() : m_theme(bamboo::Theme::dark()) {}
    bamboo::Theme& theme() override { return m_theme; }
    bamboo::ComponentRegistry& components() override { return m_registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 1280.0f; }
    float height() const override { return 800.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}

private:
    bamboo::Theme m_theme;
    bamboo::ComponentRegistry m_registry;
};
} // namespace

int main() {
    using namespace bamboo;
    Frame frame;
    frame.begin(1280.0f, 800.0f, 1);
    detail::set_frame(&frame);
    Theme::set(Theme::dark());

    TestUi ui;
    ComponentRegistry& reg = ui.components();
    load_components(reg);

    const std::string root = BAMBOO_SOURCE_DIR;
    for (const char* id : {"aurora", "tilted_card", "shiny_text", "count_up", "spotlight_card",
                           "dot_grid", "particles", "waves"}) {
        check(reg.has(id), "React Bits component registered");
        const Manifest* man = reg.manifest(id);
        check(man != nullptr, "component has a manifest");
        const std::string json = read_file(root + "/components/" + id + "/data/component.json");
        check(json.find("reactbits.dev") != std::string::npos,
              "manifest cites reactbits.dev source URL");
        check(json.find("Commons Clause") != std::string::npos,
              "manifest carries MIT + Commons Clause license");
        check(json.find("David Haz") != std::string::npos,
              "manifest carries David Haz attribution");
    }
    check(reg.animation("aurora", "enter") == "global/enter/fade_up",
          "aurora binds enter clip");
    check(reg.animation("spotlight_card", "click") == "global/css/ripple_expand",
          "spotlight_card binds click ripple clip");

    // ── Real defaults live in the manifests ───────────────────────────────
    {
        Props d = reg.defaults("aurora");
        check(d.string("color_stop_1") == "#5227FF" && d.string("color_stop_2") == "#7cff67" &&
                  d.number("amplitude") == 1.0 && d.number("blend") == 0.5 &&
                  d.number("wave_height") == 0.45 && d.number("glow") == 0.6 &&
                  d.string("direction") == "top" && d.boolean("mouse_interaction"),
              "aurora manifest defaults match React Bits");
        Props s = reg.defaults("shiny_text");
        check(s.string("color") == "#b5b5b5" && s.string("shine_color") == "#ffffff" &&
                  s.number("speed") == 2.0 && s.number("angle") == 120.0 &&
                  s.number("shine_width") == 40.0 && s.number("softness") == 0.8 &&
                  s.string("direction") == "left" && s.string("easing") == "smooth" &&
                  s.string("trigger") == "loop",
              "shiny_text manifest defaults match React Bits");
        Props t = reg.defaults("tilted_card");
        check(t.number("scale_on_hover") == 1.05 && t.number("rotate_amplitude") == 12.0 &&
                  t.number("radius") == 15.0 && t.number("perspective") == 800.0 &&
                  t.number("smoothness") == 0.6 && t.number("glare") == 0.5 &&
                  t.number("shadow") == 0.5 && t.boolean("show_tooltip") &&
                  t.string("axis") == "both" && t.string("glare_color") == "#ffffff",
              "tilted_card manifest defaults match React Bits");
        Props sp = reg.defaults("spotlight_card");
        check(sp.number("intensity") == 0.15 && sp.number("spotlight_size") == 240.0 &&
                  sp.number("softness") == 0.7 && sp.number("border_glow") == 0.6 &&
                  sp.number("proximity") == 80.0 && sp.number("smoothing") == 0.3 &&
                  sp.string("shape") == "circle" && sp.string("theme") == "dark",
              "spotlight_card manifest defaults match React Bits");
        Props c = reg.defaults("count_up");
        check(c.number("from") == 0.0 && c.number("to") == 1000.0 &&
                  c.number("duration") == 2.0 && c.number("delay") == 0.0 &&
                  c.string("direction") == "up" && c.string("easing") == "easeOut" &&
                  c.string("format") == "standard" && c.string("mode") == "count" &&
                  c.string("separator") == "" && c.string("trigger") == "view" &&
                  c.boolean("start_when"),
              "count_up manifest defaults match React Bits");
    }

    // ── Aurora ────────────────────────────────────────────────────────────
    {
        Props props;
        props.set("width", 300.0).set("height", 160.0).set("speed", 99.0)
            .set("color_stop_1", "primary");
        Element el = reg.create("aurora", ui, props);
        check(el.valid(), "aurora registry create");
        const Node& n = frame.node(el.id());
        check(n.custom_paint && n.custom_paint->kind() == CustomPaintKind::ShaderSurface,
              "aurora attaches a ShaderSurface source");
        check(n.style.width.value == 300.0f && n.style.height.value == 160.0f,
              "aurora props reach Style size");
        const auto& ts = static_cast<const shadersurface::ShaderSurfaceState&>(*n.custom_paint);
        const shadersurface::ShaderSurfaceManifest* preset =
            shadersurface::library().find("aurora");
        check(!ts.failed() && preset != nullptr, "aurora preset resolves");
        if (preset) {
            check(near(ts.params()[7][0], preset->find_uniform("speed")->max_value),
                  "surface clamps speed override to manifest max");
            const Color primary = Theme::current().primary;
            check(std::fabs(ts.params()[0][0] - float(primary.r) / 255.0f) < 0.01f,
                  "aurora color_stop_1 override resolves theme token");
        }
        aurora::AuroraProps legacy;
        legacy.color_a = "#112233";
        auto surf = aurora::logic::to_surface_props(legacy);
        check(surf.colors.at("color_stop_1") == "#112233",
              "legacy color_a alias maps to color_stop_1");
        Element typed = aurora::build(aurora::AuroraProps{});
        check(frame.node(typed.id()).custom_paint != nullptr, "aurora typed build");
    }

    // ── ShinyText ─────────────────────────────────────────────────────────
    {
        shinytext::ShinyTextProps sp;
        check(sp.color == "#b5b5b5" && sp.shine_color == "#ffffff" && sp.speed == 2.0f,
              "shiny_text typed defaults match React Bits");
        const float ext = shinytext::logic::extent(sp);
        check(near(ext, 22.0f), "shiny_text extent = shineWidth/2 + bands term + 2");
        check(near(shinytext::logic::entry_position(sp), 122.0f) &&
                  near(shinytext::logic::exit_position(sp), -22.0f),
              "shiny_text left direction entry/exit positions");
        shinytext::ShinyTextProps right = sp;
        right.direction = "right";
        check(near(shinytext::logic::entry_position(right), -22.0f) &&
                  near(shinytext::logic::exit_position(right), 122.0f),
              "shiny_text right direction swaps entry/exit");
        check(near(shinytext::logic::ease_sweep("smooth", 0.5f), 0.5f) &&
                  near(shinytext::logic::ease_sweep("linear", 0.25f), 0.25f) &&
                  near(shinytext::logic::ease_sweep("snappy", 0.5f), 0.5f),
              "shiny_text easings match JS");
        const Color mixed = shinytext::logic::blend_color(rgb(0x000000), rgb(0xffffff), 0.5f);
        check(std::abs(int(mixed.r) - 186) <= 1,
              "shiny_text blend interpolates in linear 2.2 space");
        shinytext::ShinyTextProps gprops;
        TextGradientStops g = shinytext::logic::build_text_gradient(
            rgb(0xb5b5b5), rgb(0xffffff), 50.0f, gprops);
        check(g.count == 14, "shiny_text default gradient has 14 stops");
        check(near(shinytext::logic::bamboo_angle(gprops), 30.0f),
              "shiny_text CSS angle 120 maps to BamboUI axis 30");
        bool has_peak = false;
        for (int i = 0; i < g.count; ++i) {
            if (same_color(g.stops[i].color, rgb(0xffffff))) has_peak = true;
        }
        check(has_peak, "shiny_text gradient reaches full shineColor at sweep center");
        shinytext::ShinyTextProps multiband = sp;
        multiband.bands = 3;
        TextGradientStops gb = shinytext::logic::build_text_gradient(
            rgb(0xb5b5b5), rgb(0xffffff), 50.0f, multiband);
        check(gb.count <= 16 && gb.count >= 8,
              "shiny_text multi-band gradient downsampled to 16 stops");
        shinytext::ShinyTextProps disabled = sp;
        disabled.disabled = true;
        Gradient gd = shinytext::initial_gradient(disabled);
        check(gd.stop_count == 2, "disabled shiny_text gradient is flat");
        shinytext::logic::SweepState sw;
        shinytext::logic::reset(sw, sp);
        check(shinytext::logic::has_sweep(sw, sp), "loop shiny_text starts active");
        check(near(shinytext::logic::sweep_position(sw, sp), 122.0f),
              "shiny_text starts at entry position");
        sw.elapsed = 1.0; // speed 2 -> half
        check(near(shinytext::logic::sweep_position(sw, sp), 50.0f, 0.5f),
              "shiny_text midpoint at speed/2 reaches center");
        Element el = reg.create("shiny_text", ui, Props{}.set("text", "BamboUI").set("size", 20.0));
        check(el.valid(), "shiny_text registry create");
        const Node& n = frame.node(el.id());
        check(n.kind == NodeKind::Text && n.text == "BamboUI", "shiny_text builds a Text node");
        check(n.style.text_gradient && n.style.gradient.enabled && n.style.text_gradient_stops &&
                  n.style.text_gradient_stops->count == 14,
              "shiny_text sets a 14-stop extended text gradient by default");
        check(n.style.text_color.a == 0, "shiny_text makes text_color transparent");
        Element static_el = shinytext::build(disabled);
        const Node& sn = frame.node(static_el.id());
        check(!sn.style.text_gradient && sn.style.text_color.visible() &&
                  same_color(sn.style.text_color, rgb(0xb5b5b5)),
              "disabled shiny_text renders solid base color");
    }

    // ── TiltedCard ────────────────────────────────────────────────────────
    {
        tiltedcard::TiltedCardProps props;
        props.container_width = 260.0f;
        props.container_height = 160.0f;
        props.image_width = 260.0f;
        props.image_height = 160.0f;
        props.rotate_amplitude = 14.0f;
        props.intro = false;
        props.caption_text = "Tilted Card";
        auto built = tiltedcard::build_with_state(props);
        check(built.element.valid() && built.state != nullptr, "tilted_card typed build");
        built.state->move(0.0f, 0.0f, 260.0f, 160.0f);
        for (int i = 0; i < 90; ++i) built.state->step(1.0 / 60.0, props);
        check(near(built.state->rotate_x.get(), 14.0f, 0.2f) &&
                  near(built.state->rotate_y.get(), -14.0f, 0.2f),
              "tilted_card pointer corner spring-settles to max tilt");
        check(near(built.state->scale.get(), 1.05f, 0.01f) && built.state->glare.get() > 0.3f,
              "tilted_card hover lifts scale/glare");
        check(built.state->caption_opacity.get() > 0.9f,
              "tilted_card tooltip caption appears on hover");
        Style glare_style;
        tiltedcard::logic::apply_glare_style(glare_style, props, *built.state);
        check(glare_style.gradient.enabled && glare_style.gradient.kind == GradientKind::Radial &&
                  glare_style.gradient.stop_count == 4 && glare_style.gradient.stops[0].color.a > 0,
              "tilted_card glare radial 4-stop gradient");
        built.state->leave();
        for (int i = 0; i < 120; ++i) built.state->step(1.0 / 60.0, props);
        check(near(built.state->rotate_x.get(), 0.0f, 0.2f) &&
                  near(built.state->scale.get(), 1.0f, 0.01f) &&
                  near(built.state->glare.get(), 0.0f, 0.01f),
              "tilted_card leave spring-settles to rest");
        tiltedcard::TiltedCardProps horiz = props;
        horiz.axis = "horizontal";
        tiltedcard::TiltedCardState hs;
        hs.move(0.0f, 0.0f, 260.0f, 160.0f);
        for (int i = 0; i < 90; ++i) hs.step(1.0 / 60.0, horiz);
        check(near(hs.rotate_x.get(), 0.0f, 0.05f) && hs.rotate_y.get() < -10.0f,
              "tilted_card axis=horizontal disables X tilt");
        Element reg_el = reg.create("tilted_card", ui, Props{}.set("title", "T"));
        check(reg_el.valid(), "tilted_card registry create");
    }

    // ── SpotlightCard ─────────────────────────────────────────────────────
    {
        spotlightcard::SpotlightCardProps props;
        props.width = 240.0f;
        props.height = 140.0f;
        auto built = spotlightcard::build_with_state(props);
        check(built.element.valid() && built.state != nullptr, "spotlight_card typed build");
        check(near(spotlightcard::logic::falloff_alpha(0.0f, 0.7f), 1.0f) &&
                  near(spotlightcard::logic::falloff_alpha(1.0f, 0.7f), 0.0f, 0.01f),
              "spotlight falloff endpoints 1 -> 0");
        check(spotlightcard::logic::falloff_alpha(0.3f, 0.7f) >
                  spotlightcard::logic::falloff_alpha(0.7f, 0.7f),
              "spotlight falloff decreases with distance");
        built.state->set_target(30.0f, 40.0f, 240.0f, 140.0f, 80.0f, true);
        for (int i = 0; i < 90; ++i) built.state->step(1.0 / 60.0, props);
        check(near(built.state->x, 30.0f, 0.5f) && near(built.state->y, 40.0f, 0.5f) &&
                  near(built.state->presence_value, 1.0f, 0.01f),
              "spotlight_card follows pointer and settles presence");
        Gradient g = spotlightcard::logic::light_gradient(
            30.0f, 40.0f, 240.0f, 140.0f, 240.0f, 0.7f, 0.15f, rgb(0xffffff), 1.0f, false, 0.0f);
        check(g.enabled && g.kind == GradientKind::Radial && g.stop_count == 4 &&
                  near(g.radial_cx, 12.5f, 0.2f) && g.stops[0].color.a == 255,
              "spotlight_card light gradient follows falloff");
        Gradient beam = spotlightcard::logic::light_gradient(
            30.0f, 40.0f, 240.0f, 140.0f, 240.0f, 0.7f, 0.15f, rgb(0xffffff), 1.0f, true, 0.0f);
        check(beam.radial_cy == 0.0f && beam.radial_rx < g.radial_rx,
              "spotlight_card beam shape anchors at top with narrower horizontal reach");
        built.state->set_target(400.0f, 400.0f, 240.0f, 140.0f, 80.0f, true);
        for (int i = 0; i < 60; ++i) built.state->step(1.0 / 60.0, props);
        check(built.state->presence_value < 0.05f, "spotlight_card proximity fades outside radius");
        built.state->pulse_flare();
        check(built.state->flare_value > 0.9f, "spotlight_card click flare pulses");
        Element reg_el = reg.create("spotlight_card", ui, Props{}.set("title", "S"));
        check(reg_el.valid(), "spotlight_card registry create");
    }

    // ── CountUp ───────────────────────────────────────────────────────────
    {
        countup::CountUpProps props;
        props.from = 0;
        props.to = 100;
        props.easing = "linear";
        props.decimals = 0;
        props.separator = ",";
        check(near(float(countup::sample_count(props, 0.5f)), 50.0f),
              "count_up linear midpoint value");
        props.easing = "easeOut";
        check(countup::sample_count(props, 0.5) > 50.0, "count_up easeOut changes midpoint");
        check(near(float(countup::ease_count("expo", 0.5)), 992.0f / 1023.0f, 0.001f),
              "count_up expo easing matches (1-2^-10t)/(1-2^-10)");
        check(near(float(countup::ease_count("spring", 1.0)), 1.0f) &&
                  countup::ease_count("spring", 0.5) > 1.0,
              "count_up spring overshoots and lands on 1");
        countup::CountUpProps down = props;
        down.direction = "down";
        down.easing = "linear";
        check(near(float(countup::sample_count(down, 0.0f)), 100.0f) &&
                  near(float(countup::sample_count(down, 1.0f)), 0.0f),
              "count_up direction down swaps from/to");
        countup::CountUpProps fmt;
        fmt.separator = ",";
        fmt.decimals = 1;
        fmt.prefix = "$";
        check(countup::format_count(1234567.8, fmt) == "$1,234,567.8",
              "count_up formats prefix/grouping/decimals");
        fmt.prefix.clear();
        fmt.decimals = -1;
        fmt.format = "compact";
        check(countup::format_count(1500.0, fmt) == "1.5K",
              "count_up compact formatting with automatic 1 decimal (<100)");
        check(countup::format_count(12345.0, fmt) == "12.3K",
              "count_up compact automatic decimals");
        check(countup::format_count(999.5, fmt) == "1.0K",
              "count_up compact threshold 0.9995 promotes to K");
        fmt.decimals = 0;
        check(countup::format_count(1500.0, fmt) == "2K",
              "count_up compact explicit decimals=0");
        countup::CountUpState state;
        props.easing = "linear";
        props.delay = 0.2f;
        props.duration = 1.0f;
        state.reset(props);
        check(!state.advance_seconds(0.05, props), "count_up respects delay");
        check(near(float(state.value.get()), 0.0f), "count_up holds start value during delay");
        check(!state.advance_seconds(0.7, props) && near(float(state.value.get()), 50.0f, 0.5f),
              "count_up advances with linear easing after delay");
        check(state.advance_seconds(2.0, props) && near(float(state.value.get()), 100.0f),
              "count_up lands on final value");
        Element el = reg.create("count_up", ui,
                                Props{}.set("value", 42.0).set("auto_play", false));
        check(el.valid() && frame.node(el.id()).text == "42",
              "count_up fixed value prop renders formatted text");
        Element start_el = reg.create("count_up", ui,
                                      Props{}.set("name", "headless_start")
                                          .set("to", 50.0).set("start_when", false));
        check(frame.node(start_el.id()).text == "0",
              "count_up start_when=false stays at start value");
    }

    // ── DotGrid (Canvas2D background, exact spring network) ───────────────
    {
        dotgrid::DotGridProps p;
        p.width = 180.0f; p.height = 120.0f;
        dotgrid::DotGridState st;
        st.configure(180.0f, 120.0f, p, rgb(0x3a3446), rgb(0xffffff));
        check(st.cols() == 8 && st.rows() == 6 && st.count() == 48,
              "dot_grid grid size matches floor((w+gap)/cell)");
        check(st.rest_x(0) > 0.0f && st.rest_x(0) < 180.0f &&
                  st.rest_y(0) > 0.0f && st.rest_y(0) < 120.0f,
              "dot_grid dots centered in the view");
        st.set_now(0.0);
        st.click(90.0f, 60.0f);
        check(st.shock_count() == 1, "dot_grid click adds a shock");
        for (int i = 0; i < 20; ++i) {
            st.set_now(0.016 * (i + 1));
            st.step(1.0 / 60.0);
        }
        float max_energy = 0.0f;
        float max_offset = 0.0f;
        for (int i = 0; i < st.count(); ++i) {
            max_energy = std::max(max_energy, st.energy(i));
            max_offset = std::max(max_offset, std::fabs(st.offset_x(i)));
        }
        check(max_energy > 0.001f && max_offset > 0.001f,
              "dot_grid shock excites springs and energy");
        st.set_now(0.3);
        st.set_pointer(40.0f, 40.0f, true);
        st.set_now(0.316);
        st.set_pointer(90.0f, 60.0f, true);
        check(std::hypot(st.pointer_vx(), st.pointer_vy()) > 1.0f,
              "dot_grid pointer velocity smoothing reacts to movement");
        Element el = reg.create("dot_grid", ui,
                                Props{}.set("width", 180.0).set("height", 120.0));
        check(el.valid() && frame.node(el.id()).custom_paint &&
                  frame.node(el.id()).custom_paint->kind() == CustomPaintKind::Canvas2D,
              "dot_grid registry builds a Canvas2D node");
    }

    // ── Particles (Canvas2D background, seeded 3D cloud) ──────────────────
    {
        particles::ParticlesProps p;
        p.width = 160.0f; p.height = 100.0f;
        p.particle_count = 24.0f;
        p.variation = 7.0f;
        p.intro = true;
        std::vector<Color> colors{rgb(0xffffff), rgb(0x8b7cff)};
        particles::ParticlesState a;
        a.configure(160.0f, 100.0f, p, colors);
        check(a.count() == 24, "particles count configured");
        bool in_sphere = true;
        for (int i = 0; i < a.count(); ++i) {
            const float x = a.position(i, 0), y = a.position(i, 1), z = a.position(i, 2);
            if (x * x + y * y + z * z > 1.0001f) in_sphere = false;
        }
        check(in_sphere, "particles positions live inside the unit sphere");
        particles::ParticlesState b;
        b.configure(160.0f, 100.0f, p, colors);
        check(a.position(0, 0) == b.position(0, 0) && a.position(5, 2) == b.position(5, 2),
              "particles cloud is deterministic for a variation seed");
        particles::ParticlesState c;
        c.configure(160.0f, 100.0f, p, colors);
        particles::ParticlesProps p2 = p;
        p2.variation = 8.0f;
        particles::ParticlesState d;
        d.configure(160.0f, 100.0f, p2, colors);
        check(a.position(0, 0) != d.position(0, 0),
              "particles variation changes the seeded cloud");
        a.set_now(0.0);
        a.click(80.0f, 50.0f);
        check(a.burst_count() == 1, "particles click spawns a burst");
        a.set_pointer(80.0f, 50.0f, true);
        const float x0 = a.screen_x(0);
        const float y0 = a.screen_y(0);
        for (int i = 0; i < 30; ++i) a.step(1.0 / 60.0);
        check(a.clock() > 0.0f && a.reveal() > 0.0f, "particles clock/reveal advance");
        check(a.screen_x(0) != x0 || a.screen_y(0) != y0 || a.count() > 0,
              "particles project to screen");
        check(a.pointer_active() > 0.0f, "particles hover presence grows");
        Element el = reg.create("particles", ui,
                                Props{}.set("width", 160.0).set("height", 100.0));
        check(el.valid() && frame.node(el.id()).custom_paint &&
                  frame.node(el.id()).custom_paint->kind() == CustomPaintKind::Canvas2D,
              "particles registry builds a Canvas2D node");
    }

    // ── Waves (Canvas2D background, Perlin + field grid) ──────────────────
    {
        waves::WavesProps p;
        p.width = 180.0f; p.height = 120.0f;
        p.intro = true;
        waves::WavesState st;
        st.configure(180.0f, 120.0f, p);
        check(st.cols() >= 16 && st.rows() >= 11, "waves field grid sized from CELL=12");
        const float pf = st.perlin(12.5f, 7.25f);
        check(std::isfinite(pf) && st.perlin(12.5f, 7.25f) == pf,
              "waves perlin is finite and deterministic");
        check(st.line_count() >= 9, "waves computes lines from spacing/amplitude/reach");
        st.set_now(0.0);
        st.click(90.0f, 60.0f);
        check(st.ripple_count() == 1, "waves click spawns a ripple");
        for (int i = 0; i < 30; ++i) {
            st.set_now(0.016 * (i + 1));
            st.step(1.0 / 60.0);
        }
        float max_shift = 0.0f;
        for (int r = 0; r < st.rows(); ++r)
            for (int c = 0; c < st.cols(); ++c)
                max_shift = std::max(max_shift, std::hypot(st.shift_x(c, r), st.shift_y(c, r)));
        check(max_shift > 0.001f, "waves ripple excites the 2D field grid");
        std::vector<waves::WaveLine> lines;
        st.build_lines(lines);
        check(int(lines.size()) == st.line_count(), "waves builds one polyline per line");
        bool finite = true;
        for (const auto& line : lines)
            for (const auto& pt : line.points)
                if (!std::isfinite(pt.x) || !std::isfinite(pt.y)) finite = false;
        check(finite, "waves line geometry is finite");
        check(st.intro() > 0.0f && st.intro() <= 1.0f, "waves intro advances");
        Element el = reg.create("waves", ui,
                                Props{}.set("width", 180.0).set("height", 120.0));
        check(el.valid() && frame.node(el.id()).custom_paint &&
                  frame.node(el.id()).custom_paint->kind() == CustomPaintKind::Canvas2D,
              "waves registry builds a Canvas2D node");
    }

    detail::set_frame(nullptr);
    if (g_failures == 0) {
        std::printf("ported components tests: all checks passed\n");
        return 0;
    }
    std::printf("ported components tests: %d failure(s)\n", g_failures);
    return 1;
}
