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

#include "view.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/canvas/CanvasPreset.hpp>
#include <bamboo/components/aurora/AuroraApi.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/components/effects/EffectsApi.hpp>
#include <bamboo/components/scene3d/Scene3DApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/effects/PostEffectChain.hpp>
#include <bamboo/scene3d/SceneLibrary.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <vector>

using namespace bamboo;

namespace gpu_showcase {

namespace {

constexpr float kPagePad = 20.0f;
constexpr float kCardWidth = 360.0f;
constexpr float kMediaHeight = 168.0f;
constexpr float kSceneHeight = 172.0f;
// Showcase palette: named tokens so the demo layout has no anonymous colors.
constexpr Color kShowcaseBg = rgb(0x05060a);
constexpr Color kShowcaseSurface = rgb(0x0b0d14);
constexpr Color kShowcaseSurfaceAlt = rgb(0x111522);
constexpr Color kShowcaseFg = rgb(0xf2f4f8);
constexpr Color kShowcaseMuted = rgb(0x9aa3b5);
constexpr Color kShowcaseBorder = rgb(0x1d2333);
constexpr Color kAccentPurple = rgb(0x7c5cff);
constexpr Color kAccentTeal = rgb(0x2ee6d6);
constexpr Color kAccentDanger = rgb(0xff6b8a);
constexpr Color kAccentAmber = rgb(0xffb86b);
constexpr Color kAccentGold = rgb(0xffd166);
constexpr Color kCanvasText = rgb(0xf2f2f2);
constexpr Color kCanvasBg0 = rgb(0x0b1020);
constexpr Color kCanvasBg1 = rgb(0x17103a);
constexpr Color kEffectGradientFrom = rgb(0x2a1f6e);
constexpr Color kEffectGradientTo = rgb(0x0f7c8a);
constexpr const char* kScrollbarColor = "#6e768a";
constexpr const char* kDitherColorA = "#0b0d12";
constexpr const char* kDitherColorB = "#f2f2f2";
constexpr const char* kCountUpColor = "#f2f4f8";

Element label(std::string_view value, float size, Color color, FontWeight weight = FontWeight::Regular) {
    Element el = text(std::string(value));
    el.text_size(size).text_color(color).font_weight(weight).text_selectable(false)
        .leading(1.25f).text_wrap(TextWrap::Wrap);
    return el;
}

Element section_title(std::string_view title, std::string_view subtitle, const Theme& th) {
    Element col = div();
    col.flex_col().gap(2.0f).w(pct(100.0f)).shrink(0.0f);
    col.child(label(title, 14.0f, th.fg, FontWeight::SemiBold));
    col.child(label(subtitle, 10.5f, th.fg_muted));
    return col;
}

Element card(std::string_view title, std::string_view note, Element content, const Theme& th,
             std::string_view badge = {}) {
    Element c = div();
    c.flex_col().gap(8.0f).p(12.0f).rounded(th.radius_lg).bg(th.surface)
        .border(1.0f, th.border).w(px(kCardWidth + 24.0f)).shrink(0.0f);
    Element head = div();
    head.flex().items_center().justify_between().gap(8.0f).w(pct(100.0f));
    head.child(label(title, 11.5f, th.fg, FontWeight::Medium));
    if (!badge.empty()) {
        Element tag = div();
        tag.flex().items_center().px(6.0f).py(2.0f).rounded(th.radius_xs)
            .bg(th.surface_alt).border(1.0f, th.border);
        tag.child(label(badge, 9.0f, th.fg_muted));
        head.child(tag);
    }
    c.child(head);
    c.child(content);
    if (!note.empty()) c.child(label(note, 9.5f, th.fg_muted));
    return c;
}

std::shared_ptr<canvas::Canvas2D> make_showcase_canvas() {
    auto c = std::make_shared<canvas::Canvas2D>();
    c->set_paint_hz(30.0f);
    c->set_animation_callback([](canvas::Canvas2D& g, double time) {
        const float t = float(time);
        g.clear();
        g.save();
        g.set_fill_linear(0.0f, 0.0f, kCardWidth, kMediaHeight,
                          {{0.0f, kCanvasBg0}, {1.0f, kCanvasBg1}});
        g.fill_round_rect(0.0f, 0.0f, kCardWidth, kMediaHeight, 10.0f);

        // Radial halo behind the rings.
        g.set_fill(canvas::Paint::radial(kCardWidth * 0.5f, kMediaHeight * 0.5f, 86.0f,
                                 {{0.0f, with_alpha(kAccentPurple, 0.32f)},
                                  {1.0f, with_alpha(kAccentPurple, 0.0f)}}));
        g.fill_circle(kCardWidth * 0.5f, kMediaHeight * 0.5f, 86.0f);

        // Rotating arc + pulsing rings.
        g.set_fill(canvas::Paint::none());
        g.set_stroke(kAccentPurple);
        g.set_line_width(3.0f);
        g.begin_path();
        g.arc(kCardWidth * 0.5f, kMediaHeight * 0.5f, 48.0f + 5.0f * std::sin(t * 2.0f), 0.0f,
              6.2831853f, false);
        g.stroke();
        g.set_stroke(kAccentTeal);
        g.set_line_width(2.0f);
        g.begin_path();
        g.arc(kCardWidth * 0.5f, kMediaHeight * 0.5f, 32.0f, t, t + 4.4f, false);
        g.stroke();
        g.set_stroke(kAccentAmber);
        g.begin_path();
        g.arc(kCardWidth * 0.5f, kMediaHeight * 0.5f, 18.0f, -t * 1.4f, -t * 1.4f + 3.0f, false);
        g.stroke();

        // Rotating 5-point star path.
        std::vector<canvas::CanvasPoint> star;
        star.reserve(10);
        for (int i = 0; i < 10; ++i) {
            const float r = (i % 2 == 0) ? 13.0f : 6.0f;
            const float a = t * 0.8f + float(i) * 3.14159265f / 5.0f;
            star.push_back({kCardWidth * 0.5f + std::cos(a) * r,
                            kMediaHeight * 0.5f + std::sin(a) * r});
        }
        g.set_fill(kAccentGold);
        g.fill_polygon(star);

        // Gradient chip + text via the existing text stack.
        g.set_fill(canvas::Paint::linear(14.0f, 0.0f, 104.0f, 0.0f,
                                 {{0.0f, kAccentPurple}, {1.0f, kAccentTeal}}));
        g.fill_round_rect(14.0f, 14.0f, 92.0f, 18.0f, 6.0f);
        g.set_font(11.0f, true);
        g.set_text_align(canvas::CanvasTextAlign::Left);
        g.set_fill(kCanvasText);
        g.fill_text("Canvas2D · SDF batch", 14.0f, kMediaHeight - 14.0f);
        g.restore();
    });
    return c;
}

} // namespace

Theme theme() {
    Theme t = Theme::dark();
    t.bg = kShowcaseBg;
    t.surface = kShowcaseSurface;
    t.surface_alt = kShowcaseSurfaceAlt;
    t.fg = kShowcaseFg;
    t.fg_muted = kShowcaseMuted;
    t.border = kShowcaseBorder;
    t.primary = kAccentPurple;
    t.primary_fg = colors::white;
    t.danger = kAccentDanger;
    t.success = kAccentTeal;
    t.shadow_color = rgba(0x000000, 170);
    t.radius_lg = 12.0f;
    return t;
}

Element build(Ui& ui) {
    const Theme& th = ui.theme();
    Element root = ui.components().create(
        "base", ui,
        Props{}.set("padding", double(kPagePad)).set("gap", 14.0).set("scrollbar_width", 4.0)
            .set("scrollbar_hover_width", 6.0).set("scrollbar_color", kScrollbarColor));

    Element title = text("GPU · Canvas2D · Scene3D");
    title.text_size(19.0f).font_weight(FontWeight::SemiBold).text_color(th.fg)
        .text_selectable(false).line_clamp(1).text_wrap(TextWrap::NoWrap);
    root.child(title);
    root.child(label("Fondos y componentes React Bits 1:1, render GPU offscreen, Canvas2D nativo, escena 3D con profundidad, post-proceso WGSL y showcase de los 5 ports.",
                     10.5f, th.fg_muted));

    // ── 1. React Bits backgrounds (WGSL surfaces + Canvas2D sims) ─────────
    root.child(section_title("1 · React Bits backgrounds (réplicas 1:1)",
                             "5 fondos WGSL con estado/eventos/muelles/tiempo (aurora, galaxy, orb, plasma, ripple_grid) + 3 fondos Canvas2D con AA analítico (dot_grid, particles, waves). Interacción: hover en plasma, click en orb/galaxy/ripple_grid, arrastre sobre ripple_grid.",
                             th));
    shadersurface::library().load();
    std::vector<const shadersurface::ShaderSurfaceManifest*> presets =
        shadersurface::library().presets();
    std::sort(presets.begin(), presets.end(),
              [](const auto* a, const auto* b) { return a->id < b->id; });
    Element shader_grid = div();
    shader_grid.grid().grid_cols(3).gap(12.0f).w(pct(100.0f));
    for (const shadersurface::ShaderSurfaceManifest* preset : presets) {
        shadersurface::ShaderSurfaceProps sp;
        sp.preset = preset->id;
        sp.width = kCardWidth;
        sp.height = 138.0f;
        sp.radius = 10.0f;
        Element surface = shadersurface::build(sp);
        shader_grid.child(card(preset->name, preset->attribution, surface, th, preset->id));
    }
    for (const char* id : {"dot_grid", "particles", "waves"}) {
        const Manifest* man = ui.components().manifest(id);
        if (!man) continue;
        Element bg = ui.components().create(
            id, ui,
            Props{}.set("width", double(kCardWidth)).set("height", 138.0).set("radius", 10.0));
        shader_grid.child(card(man->name, "React Bits " + man->name + " · Canvas2D · simulación 1:1",
                               bg, th, id));
    }
    root.child(shader_grid);

    // ── 2. Canvas2D + Scene3D ──────────────────────────────────────────────
    root.child(section_title("2 · Canvas2D nativo y Scene3D",
                             "Canvas2D compila primitivas al batch SDF/triángulos/glifos; Scene3D renderiza offscreen con depth buffer y materiales custom.",
                             th));
    Element media_grid = div();
    media_grid.grid().grid_cols(3).gap(12.0f).w(pct(100.0f));
    {
        canvas::CanvasProps cp;
        cp.width = kCardWidth;
        cp.height = kMediaHeight;
        cp.radius = 10.0f;
        cp.canvas = make_showcase_canvas();
        Element canvas_el = canvas::build(cp);
        media_grid.child(card("Canvas2D animado (30 Hz)", "request_redraw / callback paint_hz / gradientes / texto / paths", canvas_el, th, "canvas"));
    }
    {
        scene3d::Scene3DProps sp;
        sp.preset = "demo_cube";
        sp.width = kCardWidth;
        sp.height = kSceneHeight;
        sp.radius = 10.0f;
        media_grid.child(card("Scene3D · demo_cube", "depth buffer · luz direccional + puntual · cubo/esfera/plano", scene3d::build(sp), th, "scene3d"));
    }
    {
        scene3d::Scene3DProps sp;
        sp.preset = "demo_custom";
        sp.width = kCardWidth;
        sp.height = kSceneHeight;
        sp.radius = 10.0f;
        media_grid.child(card("Scene3D · demo_custom", "material custom con fragment WGSL (fresnel iridiscente)", scene3d::build(sp), th, "scene3d"));
    }
    root.child(media_grid);

    // ── 3. Post-process effects ────────────────────────────────────────────
    root.child(section_title("3 · Post-proceso WGSL data-driven",
                             "shaders/effects/<id>/effect.json con pases ping-pong; integrado con Element::effect y post_process().",
                             th));
    Element fx_grid = div();
    fx_grid.grid().grid_cols(3).gap(12.0f).w(pct(100.0f));
    auto effect_panel = [&](std::string_view title, std::string_view subtitle) {
        Element panel = div();
        panel.flex_col().items_center().justify_center().gap(4.0f)
            .w(px(kCardWidth)).h(px(116.0f)).rounded(10.0f)
            .bg_gradient(kEffectGradientFrom, kEffectGradientTo, 35.0f)
            .border(1.5f, with_alpha(colors::white, 0.28f)).clip();
        panel.child(label(title, 20.0f, colors::white, FontWeight::Bold));
        panel.child(label(subtitle, 10.0f, with_alpha(colors::white, 0.8f)));
        return panel;
    };
    {
        Element panel = effect_panel("CRT", "scanlines + curvatura + aberración");
        effects::post_process(panel, "crt", {{"scanline_intensity", 0.28}, {"curvature", 0.16}, {"scanline_count", 32.0}});
        fx_grid.child(card("Post effect · crt", "1 pase · curvatura, scanlines, aberración, viñeta", panel, th, "shaders/effects/crt"));
    }
    {
        Element panel = effect_panel("DITHER", "posterize + Bayer 4×4");
        effects::post_process(panel, "dither",
                              {{"levels", 5.0}, {"pixel_size", 1.5}, {"dither_amount", 0.65},
                               {"tint", 0.7}},
                              {{"color_a", kDitherColorA}, {"color_b", kDitherColorB}});
        fx_grid.child(card("Post effect · dither", "1 pase · duotono y dithering ordenado", panel, th, "shaders/effects/dither"));
    }
    {
        Element panel = effect_panel("BLOOM", "3 pases ping-pong + viñeta");
        effects::post_process(panel, "bloom",
                              {{"threshold", 0.45}, {"intensity", 1.4}, {"radius", 2.2}});
        fx_grid.child(card("Post effect · bloom", "3 pases: bright → blur → composite", panel, th, "shaders/effects/bloom"));
    }
    root.child(fx_grid);

    // ── 4. Five ported components ──────────────────────────────────────────
    root.child(section_title("4 · Componentes portados de React Bits (MIT + Commons Clause v1.0)",
                             "Aurora · TiltedCard · ShinyText · CountUp · SpotlightCard — props data-driven, animaciones y atribución en sus manifiestos.",
                             th));
    Element ported_grid = div();
    ported_grid.grid().grid_cols(3).gap(12.0f).w(pct(100.0f));
    {
        Props p;
        p.set("width", double(kCardWidth)).set("height", 145.0).set("radius", 10.0);
        ported_grid.child(card("aurora", "React Bits Aurora 1:1 · OKLCH + snoise2 + 3 capas",
                               ui.components().create("aurora", ui, p), th, "React Bits"));
    }
    {
        Element host = div();
        host.flex().items_center().justify_center().w(px(kCardWidth)).h(px(145.0f))
            .rounded(10.0f).bg(kShowcaseSurface).border(1.0f, th.border);
        shinytext::ShinyTextProps sp;
        sp.text = "SHINY TEXT";
        sp.size = 30.0f;
        sp.color = "fg_muted";
        sp.shine_color = "fg";
        sp.speed = 2.0f;
        sp.angle = 120.0f;
        sp.shine_width = 40.0f;
        sp.softness = 0.8f;
        Element shiny = shinytext::build(sp, &ui);
        host.child(shiny);
        ported_grid.child(card("shiny_text", "React Bits ShinyText 1:1 · falloff 14 paradas + blend lineal 2.2",
                               host, th, "React Bits"));
    }
    {
        Element host = div();
        host.flex_col().items_center().justify_center().gap(4.0f).w(px(kCardWidth)).h(px(145.0f))
            .rounded(10.0f).bg(kShowcaseSurface).border(1.0f, th.border);
        countup::CountUpProps cp;
        cp.name = "showcase_count";
        cp.from = 0.0;
        cp.to = 12345.0;
        cp.duration = 2.0f;
        cp.delay = 0.0f;
        cp.easing = "easeOut";
        cp.separator = ",";
        cp.prefix = "$";
        cp.suffix = " USD";
        cp.decimals = 0;
        cp.size = 28.0f;
        cp.color = kCountUpColor;
        cp.start_when = true;
        host.child(countup::build(cp, ui));
        host.child(label("React Bits CountUp 1:1 · Signal + bind_text + easeOut/expo/spring", 9.5f, th.fg_muted));
        ported_grid.child(card("count_up", "contador 1:1 con formato y easing reales",
                               host, th, "React Bits"));
    }
    {
        Element host = div();
        host.w(px(kCardWidth)).h(px(166.0f));
        tiltedcard::TiltedCardProps tp;
        tp.container_width = kCardWidth;
        tp.container_height = 166.0f;
        tp.image_width = kCardWidth;
        tp.image_height = 166.0f;
        tp.radius = 10.0f;
        tp.title = "TiltedCard";
        tp.subtitle = "Hover me · spring 3D real";
        tp.caption_text = "Tilted Card";
        tp.rotate_amplitude = 12.0f;
        tp.scale_on_hover = 1.05f;
        tp.smoothness = 0.6f;
        tp.glare = 0.5f;
        tp.shadow = 0.5f;
        tp.intro = true;
        auto built = tiltedcard::build_with_state(tp, &ui);
        host.child(built.element);
        ported_grid.child(card("tilted_card", "React Bits TiltedCard 1:1 · muelles 240 Hz, tooltip, glare 4 paradas",
                               host, th, "React Bits"));
    }
    {
        Element host = div();
        host.w(px(kCardWidth)).h(px(166.0f));
        spotlightcard::SpotlightCardProps scp;
        scp.width = kCardWidth;
        scp.height = 160.0f;
        scp.radius = 10.0f;
        scp.padding = 24.0f;
        scp.title = "SpotlightCard";
        scp.subtitle = "Move the pointer · falloff radial 1:1";
        scp.spotlight_size = 240.0f;
        scp.intensity = 0.15f;
        scp.softness = 0.7f;
        scp.theme = "dark";
        auto built = spotlightcard::build_with_state(scp, &ui);
        host.child(built.element);
        ported_grid.child(card("spotlight_card", "React Bits SpotlightCard 1:1 · falloff/proximity/flare + borde",
                               host, th, "React Bits"));
    }
    root.child(ported_grid);

    root.child(label("Fuentes: React Bits (David Haz) — MIT + Commons Clause License Condition v1.0 · https://reactbits.dev · ver docs/en/guides/porting-reactbits.md",
                     9.5f, th.fg_muted));
    return root;
}

} // namespace gpu_showcase
