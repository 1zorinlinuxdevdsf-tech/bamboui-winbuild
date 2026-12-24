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

// Effects without a GPU: the style-level pieces every backdrop effect relies on.
// mix(Effect) is what a hover transition paints, the registry syntax is the
// declarative face of the effect, and Element::liquid_glass is its fluent one.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/effects/EffectsLogic.hpp>
#include <bamboo/components/effects/EffectsSyntax.hpp>

#include <cmath>
#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

} // namespace

int main() {
    using namespace bamboo;

    // ── mix(LiquidGlass) ────────────────────────────────────────────────────
    LiquidGlass rest;
    LiquidGlass swollen;
    swollen.magnify = 0.08f;
    swollen.tint = 0.4f;
    swollen.light = 1.2f;
    const LiquidGlass half = mix(rest, swollen, 0.5f);
    check(near(half.magnify, 0.04f), "glass magnify interpolates");
    check(near(half.tint, 0.5f), "glass tint interpolates");
    check(near(half.light, 1.1f), "glass light interpolates");
    check(half.tint_color.a == 0, "an automatic tint colour stays automatic");
    LiquidGlass red = rest;
    red.tint_color = rgb(0xFF0000);
    LiquidGlass blue = rest;
    blue.tint_color = rgb(0x0000FF);
    const LiquidGlass purple = mix(red, blue, 0.5f);
    check(purple.tint_color.r > 100 && purple.tint_color.b > 100,
          "named tint colours blend");

    // ── mix(Effect) ─────────────────────────────────────────────────────────
    Effect none;
    Effect glass;
    glass.kind = EffectKind::LiquidGlass;
    glass.glass = rest;
    check(mix(none, glass, 0.0f).kind == EffectKind::None,
          "none -> glass starts with no glass");
    const Effect ramp = mix(none, glass, 0.5f);
    check(ramp.kind == EffectKind::LiquidGlass, "none -> glass is glass midway");
    check(near(ramp.glass.refraction, 0.5f), "none -> glass ramps the bend");
    Effect blur_a;
    blur_a.kind = EffectKind::Blur;
    blur_a.blur = 4.0f;
    Effect blur_b = blur_a;
    blur_b.blur = 12.0f;
    check(near(mix(blur_a, blur_b, 0.25f).blur, 6.0f), "blur sigma interpolates");

    // ── registry syntax ─────────────────────────────────────────────────────
    Frame frame;
    frame.begin(400.0f, 300.0f, 1);
    detail::set_frame(&frame);

    Props props;
    props.set("kind", "liquid_glass")
        .set("refraction", 1.5)
        .set("tint", 0.3)
        .set("tint_color", "")
        .set("cursor_light", false)
        .set("mirror", 0.5)
        .set("shadow", 0.0);
    const effects::EffectProps parsed =
        effects::logic::resolve(effects::syntax::from_props(props));
    Element from_registry = div();
    effects::syntax::apply(from_registry, parsed);
    const Effect& applied = from_registry.style().effect;
    check(applied.kind == EffectKind::LiquidGlass, "kind liquid_glass maps to the effect");
    check(near(applied.glass.refraction, 1.5f), "refraction reaches the style");
    check(near(applied.glass.tint, 0.3f), "tint reaches the style");
    check(applied.glass.tint_color.a == 0, "an empty tint colour is automatic");
    check(!applied.glass.cursor_light, "cursor_light false reaches the style");
    check(near(applied.glass.mirror, 0.5f) && near(applied.glass.shadow, 0.0f),
          "mirror and shadow reach the style");
    check(applied.enabled(), "a glass effect is enabled");

    Props clamped;
    clamped.set("kind", "liquid_glass").set("tint", 4.0).set("dispersion", -1.0);
    const effects::EffectProps c =
        effects::logic::resolve(effects::syntax::from_props(clamped));
    check(near(c.tint, 1.0f) && near(c.dispersion, 0.0f), "out-of-range props are clamped");

    // ── Element shortcut ────────────────────────────────────────────────────
    LiquidGlass card;
    card.blur = 3.0f;
    card.tint = 0.85f;
    Element panel = div().rounded(22.0f).liquid_glass(card);
    check(panel.style().effect.kind == EffectKind::LiquidGlass, "Element::liquid_glass sets the kind");
    check(near(panel.style().effect.blur, 3.0f) && near(panel.style().effect.glass.tint, 0.85f),
          "Element::liquid_glass keeps the parameters");

    // ── Grain ───────────────────────────────────────────────────────────────
    Grain g1;
    Grain g2;
    g2.intensity = 0.2f;
    g2.scale = 3.0f;
    g2.dither = 0.8f;
    g2.speed = 4.0f;
    const Grain gm = mix(g1, g2, 0.5f);
    check(near(gm.intensity, 0.13f), "grain intensity interpolates");
    check(near(gm.scale, 2.0f), "grain scale interpolates");
    check(near(gm.dither, 0.4f), "grain dither interpolates");
    check(near(gm.speed, 2.0f), "grain speed interpolates");

    Effect grain;
    grain.kind = EffectKind::Grain;
    grain.grain = g2;
    check(grain.enabled(), "a grain effect is enabled");
    const Effect grain_half = mix(none, grain, 0.5f);
    check(grain_half.kind == EffectKind::Grain, "none -> grain is grain midway");
    check(near(grain_half.grain.intensity, 0.1f), "none -> grain ramps the noise");
    check(mix(none, grain, 0.0f).kind == EffectKind::None, "none -> grain starts off");

    Props grain_props;
    grain_props.set("kind", "grain")
        .set("intensity", 0.25)
        .set("grain_scale", 2.0)
        .set("dither", 0.5)
        .set("speed", 1.5);
    const effects::EffectProps parsed_grain =
        effects::logic::resolve(effects::syntax::from_props(grain_props));
    Element grain_element = div();
    effects::syntax::apply(grain_element, parsed_grain);
    const Effect& applied_grain = grain_element.style().effect;
    check(applied_grain.kind == EffectKind::Grain, "kind grain maps to the effect");
    check(near(applied_grain.grain.intensity, 0.25f), "intensity reaches the style");
    check(near(applied_grain.grain.scale, 2.0f), "grain_scale reaches the style");
    check(near(applied_grain.grain.dither, 0.5f), "dither reaches the style");
    check(near(applied_grain.grain.speed, 1.5f), "speed reaches the style");

    Props grain_clamped;
    grain_clamped.set("kind", "grain")
        .set("intensity", 4.0)
        .set("dither", -2.0)
        .set("grain_scale", 100.0)
        .set("speed", 100.0);
    const effects::EffectProps cg =
        effects::logic::resolve(effects::syntax::from_props(grain_clamped));
    check(near(cg.intensity, 1.0f) && near(cg.dither, 0.0f) &&
              near(cg.grain_scale, 8.0f) && near(cg.speed, 8.0f),
          "grain props are clamped");

    Element grain_api = div().grain(Grain{0.12f, 1.5f, 0.3f, 0.0f});
    check(grain_api.style().effect.kind == EffectKind::Grain, "Element::grain sets the kind");
    check(near(grain_api.style().effect.grain.intensity, 0.12f) &&
              near(grain_api.style().effect.grain.scale, 1.5f) &&
              near(grain_api.style().effect.grain.dither, 0.3f),
          "Element::grain keeps the parameters");
    Element grain_short = div().grain(0.08f, 2.0f, 0.1f, 1.0f);
    check(near(grain_short.style().effect.grain.speed, 1.0f),
          "Element::grain intensity overload reaches speed");

    // ── Border beam ─────────────────────────────────────────────────────────
    BorderBeam b1;
    BorderBeam b2;
    b2.width = 4.0f;
    b2.glow = 20.0f;
    b2.glow_strength = 1.0f;
    b2.speed = 2.0f;
    b2.beam = 0.2f;
    b2.softness = 1.0f;
    b2.from = rgb(0xFF0000);
    b2.to = rgb(0x0000FF);
    b1.from = rgb(0x0000FF);
    b1.to = rgb(0xFFFFFF);
    const BorderBeam bm = mix(b1, b2, 0.5f);
    check(near(bm.width, 2.75f), "beam width interpolates");
    check(near(bm.glow, 14.0f), "beam glow interpolates");
    check(near(bm.speed, 1.175f), "beam speed interpolates");
    check(near(bm.beam, 0.5f), "beam amount interpolates");
    check(bm.from.r > 100 && bm.from.b > 100, "beam colours interpolate");

    Effect beam_fx;
    beam_fx.kind = EffectKind::BorderBeam;
    beam_fx.border_beam = b2;
    check(beam_fx.enabled(), "a border beam is enabled");
    check(mix(none, beam_fx, 0.5f).kind == EffectKind::BorderBeam,
          "none -> border beam is a beam midway");
    check(mix(none, beam_fx, 0.0f).kind == EffectKind::None,
          "none -> border beam starts off");

    Props beam_props;
    beam_props.set("kind", "border_beam")
        .set("border_width", 2.0)
        .set("glow", 12.0)
        .set("beam_speed", 0.5)
        .set("beam_amount", 0.7)
        .set("beam_from", "#8B5CF6")
        .set("beam_to", "#22D3EE");
    const effects::EffectProps parsed_beam =
        effects::logic::resolve(effects::syntax::from_props(beam_props));
    Element beam_element = div();
    effects::syntax::apply(beam_element, parsed_beam);
    const Effect& applied_beam = beam_element.style().effect;
    check(applied_beam.kind == EffectKind::BorderBeam, "kind border_beam maps to the effect");
    check(near(applied_beam.border_beam.width, 2.0f), "border_width reaches the style");
    check(near(applied_beam.border_beam.glow, 12.0f), "glow reaches the style");
    check(near(applied_beam.border_beam.speed, 0.5f), "beam speed reaches the style");
    check(near(applied_beam.border_beam.beam, 0.7f), "beam amount reaches the style");
    check(applied_beam.border_beam.from.r == 0x8B && applied_beam.border_beam.to.b == 0xEE,
          "beam colours parse from hex");

    Props beam_clamped;
    beam_clamped.set("kind", "border_beam")
        .set("border_width", 100.0)
        .set("glow", 1000.0)
        .set("beam_amount", 4.0)
        .set("beam_softness", 0.0);
    const effects::EffectProps cb =
        effects::logic::resolve(effects::syntax::from_props(beam_clamped));
    check(near(cb.border_width, 32.0f) && near(cb.glow, 128.0f) &&
              near(cb.beam_amount, 1.0f) && near(cb.beam_softness, 0.02f),
          "border beam props are clamped");

    Element beam_api = div().border_beam(b2);
    check(beam_api.style().effect.kind == EffectKind::BorderBeam, "Element::border_beam sets the kind");
    check(near(beam_api.style().effect.border_beam.width, 4.0f),
          "Element::border_beam keeps the parameters");

    // ── Vibrancy / materials ────────────────────────────────────────────────
    Vibrancy v1;
    Vibrancy v2;
    v2.saturation = 2.4f;
    v2.brightness = 1.2f;
    v2.contrast = 1.3f;
    v2.tint = rgb(0x6D5BFF);
    v2.tint_opacity = 0.5f;
    v1.tint = rgb(0x0000FF);
    const Vibrancy vm = mix(v1, v2, 0.5f);
    check(near(vm.saturation, 2.1f), "vibrancy saturation interpolates");
    check(near(vm.brightness, 1.1f), "vibrancy brightness interpolates");
    check(near(vm.contrast, 1.15f), "vibrancy contrast interpolates");
    check(near(vm.tint_opacity, 0.25f), "vibrancy tint opacity interpolates");
    check(vm.tint.b > 100, "vibrancy tint interpolates");

    Effect vib_fx;
    vib_fx.kind = EffectKind::Vibrancy;
    vib_fx.blur = 16.0f;
    vib_fx.vibrancy = v2;
    check(vib_fx.enabled(), "a vibrancy effect is enabled");
    const Effect vib_half = mix(none, vib_fx, 0.5f);
    check(vib_half.kind == EffectKind::Vibrancy, "none -> vibrancy is vibrancy midway");
    check(near(vib_half.blur, 8.0f), "none -> vibrancy ramps the blur");
    check(mix(none, vib_fx, 0.0f).kind == EffectKind::None,
          "none -> vibrancy starts off");

    Props vib_props;
    vib_props.set("kind", "vibrancy")
        .set("blur", 16.0)
        .set("vibrancy_saturation", 2.0)
        .set("vibrancy_brightness", 0.9)
        .set("vibrancy_contrast", 1.1)
        .set("vibrancy_tint", "#6D5BFF")
        .set("vibrancy_tint_opacity", 0.3);
    const effects::EffectProps parsed_vib =
        effects::logic::resolve(effects::syntax::from_props(vib_props));
    Element vib_element = div();
    effects::syntax::apply(vib_element, parsed_vib);
    const Effect& applied_vib = vib_element.style().effect;
    check(applied_vib.kind == EffectKind::Vibrancy, "kind vibrancy maps to the effect");
    check(near(applied_vib.blur, 16.0f), "vibrancy sigma reaches the style");
    check(near(applied_vib.vibrancy.saturation, 2.0f), "saturation reaches the style");
    check(near(applied_vib.vibrancy.brightness, 0.9f), "brightness reaches the style");
    check(near(applied_vib.vibrancy.contrast, 1.1f), "contrast reaches the style");
    check(applied_vib.vibrancy.tint.b == 0xFF && near(applied_vib.vibrancy.tint_opacity, 0.3f),
          "tint reaches the style");

    Props vib_clamped;
    vib_clamped.set("kind", "material")
        .set("vibrancy_saturation", 9.0)
        .set("vibrancy_brightness", 9.0)
        .set("vibrancy_contrast", 9.0)
        .set("vibrancy_tint_opacity", 2.0);
    const effects::EffectProps cv =
        effects::logic::resolve(effects::syntax::from_props(vib_clamped));
    check(near(cv.vibrancy_saturation, 4.0f) && near(cv.vibrancy_brightness, 2.0f) &&
              near(cv.vibrancy_contrast, 4.0f) &&
              near(cv.vibrancy_tint_opacity, 1.0f),
          "vibrancy props are clamped");
    Element vib_api = div().vibrancy(14.0f, v2);
    check(vib_api.style().effect.kind == EffectKind::Vibrancy,
          "Element::vibrancy sets the kind");
    check(near(vib_api.style().effect.blur, 14.0f) &&
              near(vib_api.style().effect.vibrancy.saturation, 2.4f),
          "Element::vibrancy keeps the parameters");

    // ── Frame pointer ───────────────────────────────────────────────────────
    frame.set_pointer(12.0f, 34.0f, true);
    check(frame.pointer().inside && near(frame.pointer().x, 12.0f) &&
              near(frame.pointer().y, 34.0f),
          "the frame keeps the pointer for paint-time effects");

    detail::set_frame(nullptr);
    if (g_failures == 0) std::printf("all effects tests passed\n");
    return g_failures == 0 ? 0 : 1;
}