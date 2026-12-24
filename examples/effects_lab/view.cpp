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

#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/dragdrop/DragDropApi.hpp>
#include <bamboo/components/effects/EffectsApi.hpp>
#include <bamboo/components/icon/IconApi.hpp>
#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/resize/ResizeApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <bamboo/components/shapes/ShapesApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>
#include <bamboo/components/terminal/TerminalApi.hpp>
#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>
#include <node_modules/@proicons/react>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

using namespace bamboo;
namespace pi = bamboo::icons::proicons;

namespace effects_lab {
namespace {

constexpr float kPi = 3.14159265358979323846f;


bool lab_off(uint32_t bit) {
    static const uint32_t mask = [] {
        const char* e = std::getenv("BAMBOO_LAB_DISABLE");
        return e ? uint32_t(std::strtoul(e, nullptr, 0)) : 0u;
    }();
    return (mask & bit) != 0;
}

float hash01(int i) {
    float x = std::sin(float(i) * 12.9898f + 78.233f) * 43758.5453f;
    return x - std::floor(x);
}

void lab_tick(Ui& ui) {
    if (!ui.state().get_bool("lab_animate", true) ||
        ui.state().get_int("lab_anim_running", 0) == 0) {
        ui.state().set_int("lab_anim_running", 0);
        return;
    }
    static const float tick_dt = [] {
        const char* e = std::getenv("BAMBOO_LAB_TICK");
        const float hz = e ? std::max(1.0f, std::strtof(e, nullptr)) : 30.0f;
        return 1.0f / hz;
    }();
    float t = ui.state().get_float("lab_t", 0.0f) + tick_dt;
    if (t > 1000.0f) t -= 1000.0f;
    ui.state().set_float("lab_t", t);
    ui.request_repaint();
    ui.schedule_after(tick_dt, [&ui]() { lab_tick(ui); });
}

Element card_title(Ui& ui, const char* value, float size = 13.0f) {
    Element t = ui.components().create(
        "text", ui, Props{}.set("value", value).set("size", size).set("weight", "semibold"));
    t.text_color(ui.theme().fg);
    return t;
}

Element muted(Ui& ui, const char* value, float size = 11.0f) {
    Element t = ui.components().create("text", ui, Props{}.set("value", value).set("size", size));
    t.text_color(ui.theme().fg_muted);
    return t;
}

Color alpha_c(Color c, uint8_t a) { return Color{c.r, c.g, c.b, a}; }

Color palette_color(int i) {
    static const Color colors[] = {
        rgb(0x7C5CFF), rgb(0x22D3EE), rgb(0xFF5CA8), rgb(0xFFB454),
        rgb(0x4DE2A8), rgb(0xF472B6), rgb(0x60A5FA), rgb(0xA3E635),
    };
    return colors[size_t(i) % (sizeof(colors) / sizeof(colors[0]))];
}

Element build_hero(Ui& ui, float t) {
    const Theme& th = ui.theme();
    // Fixed logical stage; the animated background moves behind every effect.
    constexpr float kStageW = 820.0f;
    constexpr float kStageH = 560.0f;
    Element stage = div().w(pct(100.0f)).h(px(kStageH)).rounded(20.0f).clip()
                        .bg(rgb(0x070A12)).border(1.0f, rgb(0x2B3550));

    // Raster photo behind the glass so the effects have real pixels to bend
    // and blur, not just flat colour. (The animated GIF lives in the right
    // column: putting an 8 Hz animated frame behind a glass lens forced the
    // whole lens output to recompute every GIF frame.)
    stage.child(div().absolute().left(0.0f).top(0.0f).size_full()
                    .image_path("assets/images/bamboo-garden.png").opacity(0.42f));

    // Many moving colour blobs and small shapes: gives the backdrop filters
    // high-contrast motion at every edge.
    static const bool static_bg = std::getenv("BAMBOO_LAB_STATIC_BG") != nullptr;
    const bool animate_bg = !lab_off(128) && !static_bg && ui.state().get_bool("lab_animate", true);
    if (!lab_off(64) && !lab_off(1024)) for (int i = 0; i < 18; ++i) {
        const float phase = float(i) * 0.71f;
        const float x = 410.0f + std::cos(phase * 1.13f) * (150.0f + 32.0f * float(i % 5)) - 80.0f;
        const float y = 280.0f + std::sin(phase * 0.91f) * (130.0f + 28.0f * float(i % 4)) - 80.0f;
        const float size = 120.0f + hash01(i + 40) * 110.0f;
        const Color c = palette_color(i);
        Element blob = div()
                           .absolute()
                           .left(x)
                           .top(y)
                           .w(px(size))
                           .h(px(size))
                           .rounded_full()
                           .bg_gradient(alpha_c(c, 185),
                                        alpha_c(c, 40), 35.0f + float(i) * 17.0f);
        if (animate_bg) {
            const std::string role = "lab_blob_" + std::to_string(i);
            blob.motion(ui.anim().motion("effects_lab", role, "global/lab/drift", true,
                                         std::fmod(float(i) * 0.137f, 1.0f)));
        }
        stage.child(std::move(blob));
    }
    if (!lab_off(64) && !lab_off(2048)) for (int i = 0; i < 36; ++i) {
        if (lab_off(4096) && i > 0) continue;
        const float phase = float(i);
        const float x = 20.0f + hash01(i + 7) * 760.0f;
        const float y = 16.0f + hash01(i + 19) * 520.0f;
        const float size = 10.0f + hash01(i + 33) * 18.0f;
        shapes::ShapesProps sp;
        sp.shape = (i % 3 == 0) ? shapes::Shape::Triangle
                  : (i % 3 == 1) ? shapes::Shape::Polygon
                                 : shapes::Shape::Circle;
        sp.sides = 5 + (i % 4);
        sp.width = size;
        sp.height = size;
        sp.angle = phase * 20.0f;
        sp.fill = (i % 4 == 0) ? "none" : "";
        sp.thickness = (i % 4 == 0) ? 1.4f : 0.0f;
        sp.stroke = "#ffffff";
        Element s = shapes::build(sp);
        s.absolute().left(x).top(y).opacity(0.55f);
        if (animate_bg) {
            const std::string role = "lab_shape_" + std::to_string(i);
            s.motion(ui.anim().motion("effects_lab", role, "global/lab/drift_small", true,
                                      std::fmod(float(i) * 0.191f, 1.0f)));
        }
        stage.child(std::move(s));
    }

    // ── Liquid glass ────────────────────────────────────────────────────────
    LiquidGlass glass;
    glass.tint = 0.22f;
    glass.blur = 1.6f;
    glass.dispersion = 0.18f;
    glass.magnify = 0.05f;
    glass.cursor_light = true;
    glass.rim = 1.0f;
    glass.fresnel = 1.0f;
    glass.shadow = 0.9f;
    Element glass_card = div()
                             .absolute()
                             .left(24.0f)
                             .top(24.0f)
                             .w(px(300.0f))
                             .h(px(184.0f))
                             .p(16.0f)
                             .flex_col()
                             .gap(8.0f)
                             .rounded(22.0f)
                             .liquid_glass(glass)
                             .border(1.0f, rgba(0xFFFFFF, 46));
    glass_card.child(text("Liquid glass").text_size(22.0f).font_weight(FontWeight::Bold)
                         .text_color(colors::white).text_selectable(false));
    glass_card.child(text("Lente real: refracción, dispersión, rim y luz que sigue al cursor.")
                         .text_size(12.0f).text_color(rgba(0xFFFFFF, 215)).leading(1.45f)
                         .text_selectable(false));
    Element play = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Play")
            .set("height", 38.0)
            .set("radius", 999.0)
            .set("border", false)
            .set("background", "transparent")
            .set("hover_background", "transparent")
            .set("text_color", "#FFFFFF"));
    play.w(px(132.0f));
    play.liquid_glass(LiquidGlass{});
    glass_card.child(play);
    if (!lab_off(1)) stage.child(std::move(glass_card));

    // Clear glass pill floating over the moving GIF.
    LiquidGlass clear_glass;
    clear_glass.tint = 0.02f;
    clear_glass.blur = 0.8f;
    clear_glass.dispersion = 0.28f;
    clear_glass.magnify = 0.09f;
    clear_glass.cursor_light = true;
    Element lens = div()
                       .absolute()
                       .left(476.0f)
                       .top(352.0f)
                       .w(px(210.0f))
                       .h(px(58.0f))
                       .rounded_full()
                       .liquid_glass(clear_glass)
                       .flex()
                       .items_center()
                       .justify_center();
    lens.child(text("Clear lens").text_size(15.0f).font_weight(FontWeight::SemiBold)
                   .text_color(colors::white).text_selectable(false));
    if (!lab_off(1)) stage.child(std::move(lens));

    // ── Backdrop blur + mask ────────────────────────────────────────────────
    Element blur_panel = div()
                             .absolute()
                             .left(24.0f)
                             .top(232.0f)
                             .w(px(300.0f))
                             .h(px(148.0f))
                             .p(14.0f)
                             .flex_col()
                             .gap(6.0f)
                             .rounded(18.0f)
                             .border(1.0f, rgba(0xFFFFFF, 34));
    effects::blur(blur_panel, 22.0f, 0.04f, 0.86f);
    blur_panel.child(text("Backdrop blur").text_size(17.0f).font_weight(FontWeight::SemiBold)
                         .text_color(colors::white).text_selectable(false));
    blur_panel.child(text("Sigma 22 · máscara vertical · destino lleno de color en movimiento.")
                         .text_size(11.5f).text_color(rgba(0xFFFFFF, 205)).leading(1.4f)
                         .text_selectable(false));
    if (!lab_off(2)) stage.child(std::move(blur_panel));

    // ── Vibrancy / material ─────────────────────────────────────────────────
    Vibrancy vib;
    vib.saturation = 1.9f;
    vib.brightness = 1.04f;
    vib.contrast = 1.04f;
    vib.tint = rgb(0x6D5BFF);
    vib.tint_opacity = 0.22f;
    Element vib_panel = div()
                            .absolute()
                            .left(350.0f)
                            .top(24.0f)
                            .w(px(286.0f))
                            .h(px(164.0f))
                            .p(14.0f)
                            .flex_col()
                            .gap(6.0f)
                            .rounded(18.0f)
                            .vibrancy(20.0f, vib)
                            .border(1.0f, rgba(0xFFFFFF, 44));
    vib_panel.child(text("Vibrancy").text_size(18.0f).font_weight(FontWeight::Bold)
                        .text_color(colors::white).text_selectable(false));
    vib_panel.child(text("Blur + saturación + contraste + tinte. Material tipo iOS/Windows.")
                        .text_size(11.5f).text_color(rgba(0xFFFFFF, 215)).leading(1.45f)
                        .text_selectable(false));
    if (!lab_off(4)) stage.child(std::move(vib_panel));

    // ── Animated grain / dithering ──────────────────────────────────────────
    Grain grain;
    grain.intensity = 0.12f;
    grain.scale = 1.0f;
    grain.dither = 0.35f;
    grain.speed = 2.6f;
    Element grain_panel = div()
                              .absolute()
                              .left(350.0f)
                              .top(206.0f)
                              .w(px(286.0f))
                              .h(px(112.0f))
                              .p(14.0f)
                              .flex_col()
                              .gap(5.0f)
                              .rounded(18.0f)
                              .clip()
                              .bg_gradient(rgb(0x101B44), rgb(0x8B3DFF), 28.0f)
                              .grain(grain);
    grain_panel.child(text("Animated grain").text_size(16.0f).font_weight(FontWeight::Bold)
                          .text_color(colors::white).text_selectable(false));
    grain_panel.child(text("Noise + Bayer dithering a 30 Hz.")
                          .text_size(11.0f).text_color(rgba(0xFFFFFF, 215))
                          .text_selectable(false));
    if (!lab_off(8)) stage.child(std::move(grain_panel));

    // ── Border beam ─────────────────────────────────────────────────────────
    BorderBeam beam;
    beam.width = 1.8f;
    beam.glow = 11.0f;
    beam.glow_strength = 0.62f;
    beam.speed = 0.5f;
    beam.softness = 0.3f;
    beam.beam = 0.95f;
    beam.from = rgb(0x8B5CF6);
    beam.to = rgb(0x22D3EE);
    Element beam_panel = div()
                             .absolute()
                             .left(24.0f)
                             .top(400.0f)
                             .w(px(300.0f))
                             .h(px(136.0f))
                             .p(15.0f)
                             .flex_col()
                             .gap(6.0f)
                             .rounded(18.0f)
                             .bg(rgb(0x0B0E18))
                             .border_beam(beam);
    beam_panel.child(text("Border beam").text_size(18.0f).font_weight(FontWeight::Bold)
                         .text_color(colors::white).text_selectable(false));
    beam_panel.child(text("Borde cónico + arco viajero + glow, sin captura de escena.")
                         .text_size(11.5f).text_color(rgba(0xFFFFFF, 205)).leading(1.4f)
                         .text_selectable(false));
    if (!lab_off(16)) stage.child(std::move(beam_panel));

    // The registry "effects" component itself: a compact vibrancy material
    // tile in the static hero stage (kept out of scrolling content so its
    // filtered backdrop stays cacheable while lists scroll).
    Element fx_component = ui.components().create(
        "effects", ui,
        Props{}
            .set("kind", "vibrancy")
            .set("blur", 16.0)
            .set("vibrancy_saturation", 2.1)
            .set("vibrancy_brightness", 1.0)
            .set("vibrancy_contrast", 1.1)
            .set("vibrancy_tint", "#22D3EE")
            .set("vibrancy_tint_opacity", 0.16));
    fx_component.w(px(120.0f)).h(px(168.0f)).p(10.0f).flex_col().gap(4.0f)
        .rounded(16.0f).border(1.0f, rgba(0xFFFFFF, 36)).clip();
    fx_component.child(text("effects").text_size(12.0f).font_weight(FontWeight::SemiBold)
                           .text_color(colors::white).text_selectable(false));
    fx_component.child(text("vibrancy").text_size(10.0f)
                           .text_color(rgba(0xFFFFFF, 205)).text_selectable(false));
    fx_component.child(text("Material por props del registro.")
                           .text_size(9.5f).text_color(rgba(0xFFFFFF, 180)).leading(1.35f)
                           .text_selectable(false));
    fx_component.absolute().left(650.0f).top(164.0f);
    stage.child(std::move(fx_component));

    // Small elevated card with a shadow, sitting on the effects stack.
    Element elev = div()
                       .absolute()
                       .left(660.0f)
                       .top(24.0f)
                       .w(px(136.0f))
                       .h(px(128.0f))
                       .p(12.0f)
                       .rounded(18.0f)
                       .bg(rgba(0x0A0E18, 200))
                       .border(1.0f, rgba(0xFFFFFF, 34))
                       .shadow(26.0f, 12.0f, rgba(0x000000, 170))
                       .flex_col()
                       .gap(4.0f);
    elev.child(text("Shadow").text_size(14.0f).font_weight(FontWeight::Bold)
                   .text_color(colors::white).text_selectable(false));
    elev.child(text("26 px blur").text_size(10.5f).text_color(rgba(0xFFFFFF, 180))
                   .text_selectable(false));
    stage.child(std::move(elev));

    if (std::getenv("BAMBOO_LAB_TINY_FX")) {
        Element tiny = div().absolute().left(2.0f).top(2.0f).w(px(3.0f)).h(px(3.0f));
        effects::grain(tiny, Grain{0.1f, 1.0f, 0.0f, 0.0f});
        stage.child(std::move(tiny));
    }
    (void)th;
    (void)kStageW;
    return stage;
}

Element build_overlay_modal(Ui& ui) {
    overlay::OverlayProps scrim;
    scrim.index = kOverlayIndex;
    scrim.background = "#05070D";
    scrim.gradient_to = "#231B4E";
    scrim.gradient_angle = 120.0f;
    scrim.opacity = 0.74f;
    scrim.padding = 32.0f;
    scrim.state_key = "lab_modal";
    Element root = overlay::build(scrim);

    Vibrancy vib;
    vib.saturation = 1.7f;
    vib.tint = rgb(0x8B7CFF);
    vib.tint_opacity = 0.2f;
    BorderBeam beam;
    beam.width = 1.5f;
    beam.glow = 12.0f;
    beam.speed = 0.4f;
    beam.beam = 0.85f;
    beam.from = rgb(0x8B5CF6);
    beam.to = rgb(0x22D3EE);

    Element panel = ui.components().create(
        "containers", ui,
        Props{}
            .set("width", 460.0)
            .set("padding", 22.0)
            .set("gap", 12.0)
            .set("background", "#10131F")
            .set("border", true)
            .set("border_width", 1.0)
            .set("border_color", "#3C4660")
            .set("radius", 18.0)
            .set("scroll", false));
    panel.vibrancy(18.0f, vib).border_beam(beam).shadow(44.0f, 18.0f, rgba(0x000000, 180));
    panel.child(text("Effects Lab · modal").text_size(20.0f).font_weight(FontWeight::Bold)
                    .text_color(colors::white));
    panel.child(text("Overlay + vibrancy + border beam en la misma capa superior. "
                     "El scrim bloquea el puntero a la página de abajo.")
                    .text_size(13.0f).text_color(rgba(0xFFFFFF, 220)).leading(1.5f));
    Element actions = div().flex().gap(8.0f).justify_end().w(pct(100.0f));
    Element close = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Cerrar")
            .set("compact", true)
            .set("border", false)
            .set("radius", 10.0)
            .set("background", "#8B7CFF")
            .set("text_color", "#080A10"));
    close.on_click([&ui] {
        overlay::hide(ui, "lab_modal");
        ui.request_repaint();
    });
    actions.child(std::move(close));
    panel.child(std::move(actions));
    overlay::dismiss_on_outside(panel, ui, "lab_modal");
    root.child(std::move(panel));
    return root;
}

Element build_left_column(Ui& ui) {
    const Theme& th = ui.theme();
    Element col = ui.components().create(
        "containers", ui,
        Props{}
            .set("width", 330.0)
            .set("height", 920.0)
            .set("padding", 12.0)
            .set("gap", 8.0)
            .set("background", "#0C111B")
            .set("border", true)
            .set("border_width", 1.0)
            .set("border_color", "#263149")
            .set("radius", 18.0)
            .set("scroll", true)
            .set("scrollbar_liquid_glass", !lab_off(256))
            .set("scrollbar_width", 6.0)
            .set("scrollbar_hover_width", 10.0));

    col.child(card_title(ui, "Controls", 20.0f));
    col.child(muted(ui, "Inputs, selects, menus, drag & drop y scroll.", 11.5f));

    col.child(ui.components().create(
        "input", ui,
        Props{}
            .set("name", "lab_title")
            .set("value", "Effects Lab 2026")
            .set("height", 38.0)
            .set("radius", 10.0)
            .set("background", "#080C14")));
    col.child(ui.components().create(
        "multilineinput", ui,
        Props{}
            .set("name", "lab_notes")
            .set("value", "Multiline input con resize y scroll propio.\nEscribe algo para reconstruir el árbol.")
            .set("height", 86.0)
            .set("radius", 10.0)
            .set("background", "#080C14")));

    const bool c1 = ui.state().get_bool("lab_check_a", true);
    const bool c2 = ui.state().get_bool("lab_check_b", false);
    checkbox::CheckboxProps box_a;
    box_a.checked = c1;
    box_a.background = c1 ? "#8B7CFF" : "";
    box_a.border_color = "#8B7CFF";
    box_a.check_color = "#FFFFFF";
    box_a.on_change = [&ui](bool v) {
        ui.state().set_bool("lab_check_a", v);
        ui.request_repaint();
    };
    checkbox::CheckboxProps box_b;
    box_b.checked = c2;
    box_b.radius = 5.0f;
    box_b.on_change = [&ui](bool v) {
        ui.state().set_bool("lab_check_b", v);
        ui.request_repaint();
    };
    Element check_row = div().flex().items_center().gap(10.0f);
    check_row.child(checkbox::build(box_a, ui));
    check_row.child(text("Liquid glass").text_size(12.0f).text_color(th.fg));
    check_row.child(checkbox::build(box_b, ui));
    check_row.child(text("Grain").text_size(12.0f).text_color(th.fg));
    col.child(std::move(check_row));

    const bool animate = ui.state().get_bool("lab_animate", true);
    toggle::SwitchProps anim_switch;
    anim_switch.checked = animate;
    anim_switch.width = 46.0f;
    anim_switch.height = 24.0f;
    anim_switch.track_on_color = "#4DE2A8";
    anim_switch.thumb = icons::read_svg(pi::checkmark.path);
    anim_switch.thumb_content_size = 12.0f;
    anim_switch.on_change = [&ui](bool v) {
        ui.state().set_bool("lab_animate", v);
        ui.state().set_int("lab_anim_running", 0);
        ui.request_repaint();
    };
    Element anim_row = div().flex().items_center().gap(10.0f);
    anim_row.child(toggle::build(anim_switch, ui));
    anim_row.child(text(animate ? "Fondo animado 30 Hz ON" : "Fondo animado 30 Hz OFF").text_size(12.0f)
                       .text_color(th.fg));
    col.child(std::move(anim_row));

    const float volume = ui.state().get_float("lab_volume", 62.0f);
    slider::SliderProps vol;
    vol.value = volume;
    vol.width = 280.0f;
    vol.step = 1.0f;
    vol.on_change = [&ui](float v) {
        ui.state().set_float("lab_volume", v);
        ui.request_repaint();
    };
    col.child(slider::build(vol));

    select::SelectProps preset;
    preset.name = "lab_preset";
    preset.value = ui.state().get_string("lab_preset", "ultra");
    preset.placeholder = "Material";
    preset.width = 280.0f;
    preset.height = 36.0f;
    preset.radius = 10.0f;
    preset.chevron = icons::read_svg(pi::chevron_down.path);
    preset.on_change = [&ui](std::string v) {
        ui.state().set_string("lab_preset", v);
        ui.request_repaint();
    };
    for (const auto& pair : {std::pair{"ultra", "Ultra glass"},
                             std::pair{"acrylic", "Acrylic"},
                             std::pair{"mica", "Mica"}}) {
        menu::MenuItem item;
        item.label = pair.second;
        item.value = pair.first;
        item.icon = icons::read_svg(pi::folder.path);
        preset.menu.items.push_back(item);
    }
    col.child(select::build(ui, preset));

    Element buttons = div().flex().wrap().gap(6.0f);
    Element repaint = ui.components().create(
        "button", ui,
        Props{}.set("value", "Repaint").set("compact", true).set("radius", 9.0)
            .set("background", "#1A2234").set("hover_background", "#26314B"));
    repaint.on_click([&ui] { ui.request_repaint(); });
    buttons.child(std::move(repaint));

    Element modal_btn = ui.components().create(
        "button", ui,
        Props{}.set("value", "Abrir overlay").set("compact", true).set("radius", 9.0)
            .set("background", "#8B7CFF").set("text_color", "#080A10"));
    modal_btn.on_click([&ui] { overlay::show(ui, "lab_modal"); });
    buttons.child(std::move(modal_btn));

    tooltip::TooltipProps tip;
    tip.compact = true;
    tip.value = "Tooltip attach · 0.4s";
    tip.background = "#151C2A";
    tip.border_color = "#3A4660";
    tip.radius = 9.0f;
    Element tip_btn = ui.components().create(
        "button", ui,
        Props{}.set("value", "Tooltip").set("compact", true).set("radius", 9.0)
            .set("background", "#1A2234").set("hover_background", "#26314B"));
    tooltip::attach(ui, tip_btn, tip, 0.0f, 8.0f);
    buttons.child(tip_btn);
    col.child(std::move(buttons));

    // Context menu zone.
    const bool ctx_open = ui.state().get_bool("lab_ctx_open", false);
    Element zone = div().w(pct(100.0f)).h(px(128.0f)).rounded(12.0f).bg(rgb(0x080C14))
                       .border(1.0f, th.border).flex().items_center().justify_center();
    zone.child(text(ctx_open ? "Menú abierto" : "Click derecho aquí").text_size(12.0f)
                   .text_color(th.fg_muted).text_selectable(false));
    zone.on_right_click([&ui](float x, float y) {
        ui.state().set_float("lab_ctx_x", x);
        ui.state().set_float("lab_ctx_y", y);
        ui.state().set_bool("lab_ctx_open", true);
        ui.request_repaint();
    });
    if (ctx_open) {
        menu::ContextMenuProps panel;
        panel.width = 190.0f;
        panel.radius = 9.0f;
        panel.border_color = "#3C4660";
        panel.item_hover_background = "#26314B";
        menu::MenuItem item_a;
        item_a.label = "Acción A";
        item_a.value = "a";
        item_a.icon = icons::read_svg(pi::home.path);
        item_a.on_select = [&ui] {
            ui.state().set_string("lab_ctx_last", "Acción A");
            ui.state().set_bool("lab_ctx_open", false);
            ui.request_repaint();
        };
        panel.items.push_back(item_a);
        menu::MenuItem item_b;
        item_b.label = "Acción B";
        item_b.value = "b";
        item_b.icon = icons::read_svg(pi::heart.path);
        item_b.icon_position = "end";
        item_b.on_select = [&ui] {
            ui.state().set_string("lab_ctx_last", "Acción B");
            ui.state().set_bool("lab_ctx_open", false);
            ui.request_repaint();
        };
        panel.items.push_back(item_b);
        const float mx = std::clamp(ui.state().get_float("lab_ctx_x", 20.0f), 0.0f, 130.0f);
        const float my = std::clamp(ui.state().get_float("lab_ctx_y", 10.0f), 0.0f, 52.0f);
        Element menu_el = menu::build(panel);
        menu_el.absolute().left(mx).top(my).index(kOverlayIndex);
        menu_el.on_click_outside([&ui] {
            ui.state().set_bool("lab_ctx_open", false);
            ui.request_repaint();
        });
        zone.child(std::move(menu_el));
    }
    col.child(std::move(zone));
    col.child(muted(ui, ("Última acción: " +
                         ui.state().get_string("lab_ctx_last", "ninguna")).c_str(), 10.5f));

    // Scroll component with many rows.
    Element list = ui.components().create(
        "scroll", ui,
        Props{}
            .set("width", 282.0)
            .set("height", 150.0)
            .set("padding", 8.0)
            .set("gap", 4.0)
            .set("scrollbar_side", "left")
            .set("scrollbar_width", 4.0)
            .set("scrollbar_hover_width", 8.0)
            .set("scrollbar_liquid_glass", !lab_off(256))
            .set("scrollbar_track_liquid_glass", !lab_off(256)));
    list.bg(rgb(0x080C14)).border(1.0f, th.border).rounded(12.0f);
    for (int i = 0; i < 14; ++i) {
        Element row = ui.components().create(
            "text", ui,
            Props{}
                .set("value", "Fila " + std::to_string(i + 1) + " · glass scrollbar en el viewport")
                .set("size", 11.0));
        row.text_color(i % 2 == 0 ? th.fg : th.fg_muted);
        list.child(std::move(row));
    }
    col.child(std::move(list));

    // Drag & drop lanes.
    Element lanes = div().flex().gap(8.0f).w(pct(100.0f));
    const char* lane_defs[2] = {"Inbox", "Done"};
    const char* item_keys[2] = {"lens", "beam"};
    const char* item_labels[2] = {"Lente", "Beam"};
    for (int li = 0; li < 2; ++li) {
        std::string lane_key = li == 0 ? "lab_lane_inbox" : "lab_lane_done";
        const bool over = dragdrop::target() == lane_key;
        Element lane = div().flex_col().gap(5.0f).p(7.0f).w(pct(50.0f)).h(px(126.0f))
                           .rounded(10.0f)
                           .bg(over ? rgb(0x1E2940) : rgb(0x080C14))
                           .border(1.0f, over ? th.fg : th.border);
        lane.key(lane_key);
        dragdrop::DragDropProps target;
        target.mode = "drop";
        target.accepts = "*";
        dragdrop::apply(lane, target);
        lane.on_drop([&ui, lane_key](const DropEvent& e) {
            for (const std::string& moved : e.items) {
                ui.state().set_string("lab_item_lane_" + moved, lane_key);
            }
            ui.state().set_string("lab_ctx_last", "Drop " + e.item + " → " + lane_key);
            ui.request_repaint();
        });
        lane.child(muted(ui, lane_defs[li], 10.5f));
        for (int ii = 0; ii < 2; ++ii) {
            const std::string item_key = item_keys[ii];
            const std::string item_lane_key = "lab_item_lane_" + item_key;
            const std::string current = ui.state().get_string(
                item_lane_key, ii == 0 ? "lab_lane_inbox" : "lab_lane_done");
            if (current != lane_key) continue;
            const bool carried = dragdrop::moving(item_key);
            Element chip = div().flex().items_center().gap(5.0f).px(7.0f).py(5.0f)
                               .rounded(8.0f).bg(rgb(0x1A2234)).border(1.0f, rgb(0x34415C));
            chip.opacity(carried ? 0.72f : 1.0f);
            chip.child(icon::set(ii == 0 ? pi::home : pi::heart).size(13.0f).color("#8B7CFF"));
            chip.child(text(item_labels[ii]).text_size(11.5f).text_color(th.fg));
            dragdrop::DragDropProps source;
            source.mode = "both";
            source.key = item_key;
            source.accepts = "*";
            dragdrop::apply(chip, source);
            lane.child(std::move(chip));
        }
        lanes.child(std::move(lane));
    }
    col.child(std::move(lanes));

    // The "base" component as a compact status card (registry id: base).
    Element base_node = ui.components().create(
        "base", ui, Props{}.set("padding", 9.0).set("gap", 3.0).set("scroll", false));
    base_node.bg(rgb(0x111827)).border(1.0f, rgb(0x2A3447)).rounded(12.0f);
    base_node.child(text("base · 25/25 componentes").text_size(11.5f)
                        .font_weight(FontWeight::SemiBold).text_color(th.fg));
    base_node.child(muted(ui, "titlebar · base · containers · scroll · text · button · input · multilineinput · checkbox · switch · slider · select · colorpicker · contextmenu · dragdrop · resize · overlay · tooltip · effects · icon · shapes · imagecontainer · gifviewer · markdown · code_editor · terminal", 9.5f));
    col.child(std::move(base_node));
    return col;
}

Element build_right_column(Ui& ui) {
    const Theme& th = ui.theme();
    Element col = ui.components().create(
        "scroll", ui,
        Props{}
            .set("width", 400.0)
            .set("height", 920.0)
            .set("padding", 12.0)
            .set("gap", 10.0)
            .set("scrollbar_liquid_glass", !lab_off(256))
            .set("scrollbar_hover_liquid_glass", !lab_off(256))
            .set("scrollbar_width", 6.0)
            .set("scrollbar_hover_width", 10.0));
    col.bg(rgb(0x0C111B));

    col.child(card_title(ui, "All components", 18.0f));
    col.child(muted(ui, "25/25 familias · colorpicker, resize, media, terminal, shapes, icon, markdown...", 11.0f));

    colorpicker::ColorPickerProps cp;
    cp.value = ui.state().get_string("lab_cp", "#8B7CFF");
    cp.width = 300;
    cp.show_alpha = true;
    cp.show_presets = true;
    cp.state_key = "lab_cp";
    col.child(colorpicker::build(ui, cp));

    // Resize split component.
    Element split = div().flex().gap(2.0f).w(pct(100.0f)).h(px(142.0f));
    Element pane_a = div().grow(1.0f).basis(px(0.0f)).p(10.0f).rounded(12.0f).bg(rgb(0x111827))
                         .border(1.0f, th.border).flex_col().gap(4.0f);
    pane_a.child(text("Resize A").text_size(12.5f).font_weight(FontWeight::SemiBold).text_color(th.fg));
    pane_a.child(muted(ui, "Arrastra la barra", 10.0f));
    split.child(std::move(pane_a));
    resize::ResizeProps rp;
    rp.axis = resize::ResizeAxis::Horizontal;
    rp.handle = resize::ResizeHandle::Capsule;
    rp.thickness = 9.0f;
    rp.ratio = 0.55f;
    rp.key = "lab_split";
    split.child(resize::build(rp));
    Element pane_b = div().grow(1.0f).basis(px(0.0f)).p(10.0f).rounded(12.0f).bg(rgb(0x111827))
                         .border(1.0f, th.border).flex_col().gap(4.0f);
    pane_b.child(text("Resize B").text_size(12.5f).font_weight(FontWeight::SemiBold).text_color(th.fg));
    pane_b.child(muted(ui, "ratio persistente", 10.0f));
    split.child(std::move(pane_b));
    col.child(std::move(split));

    // ImageContainer registry, three formats + GIF registry.
    Element media_row = div().flex().gap(8.0f).w(pct(100.0f));
    const char* images[2] = {"assets/images/bamboo-garden.png", "assets/images/bamboo-garden.webp"};
    for (const char* src : images) {
        Element img = ui.components().create(
            "imagecontainer", ui,
            Props{}
                .set("src", src)
                .set("width", 168.0)
                .set("height", 112.0)
                .set("fit", "cover")
                .set("radius", 12.0)
                .set("background", "#080C14"));
        media_row.child(std::move(img));
    }
    col.child(std::move(media_row));

    // Shapes + icons.
    Element shape_row = div().flex().wrap().items_center().gap(8.0f).w(pct(100.0f));
    {
        shapes::ShapesProps s = shapes::ShapesProps{};
        s.shape = shapes::Shape::Triangle;
        s.width = 42.0f;
        s.height = 42.0f;
        s.fill = "primary";
        shape_row.child(shapes::build(s));
        s.shape = shapes::Shape::Polygon;
        s.sides = 6;
        s.width = 44.0f;
        s.height = 44.0f;
        s.fill = "none";
        s.thickness = 2.5f;
        s.stroke = "success";
        shape_row.child(shapes::build(s));
        s.shape = shapes::Shape::Line;
        s.width = 92.0f;
        s.height = 32.0f;
        s.angle = 24.0f;
        s.thickness = 5.0f;
        s.stroke = "primary";
        shape_row.child(shapes::build(s));
    }
    for (const auto& handle : {pi::home, pi::folder, pi::search, pi::heart, pi::checkmark, pi::person}) {
        Element box = div().flex().items_center().justify_center().w(px(34.0f)).h(px(34.0f))
                          .rounded(9.0f).bg(rgb(0x141B2B)).border(1.0f, th.border);
        box.child(icon::set(handle).size(18.0f).color("#B8C4FF"));
        shape_row.child(std::move(box));
    }
    col.child(std::move(shape_row));

    // Terminal component (real PTY).
    Element term_host = div().w(pct(100.0f)).h(px(180.0f)).rounded(12.0f).clip()
                            .border(1.0f, th.border).bg(rgb(0x05070C));
    terminal::Props tp;
    tp.name = "effects_lab_terminal";
    tp.font_family = "monospace";
    tp.font_size = 11.0f;
    tp.line_height = 1.2f;
    tp.padding = 7.0f;
    tp.scrollback = 1000;
    tp.copy_on_select = true;
    term_host.child(terminal::build(ui, tp));
    col.child(std::move(term_host));

    // Registry markdown component (small, scrollable).
    Element md = ui.components().create(
        "markdown", ui,
        Props{}
            .set("source",
                 "## Effects Lab notes\n\n"
                 "Todos los **componentes** en una sola app.\n\n"
                 "- [x] Liquid glass\n- [x] Vibrancy\n- [x] Grain / border beam\n\n"
                 "| efecto | coste |\n|---|---|\n| blur | alto |\n| glass | muy alto |\n")
            .set("key", "lab_md_right")
            .set("scroll", true)
            .set("size", 11.5)
            .set("line_height", 1.45)
            .set("show_properties", false));
    md.h(px(170.0f));
    col.child(std::move(md));

    col.child(muted(ui, "GIF viewer · frames animados (scroll para verlo)", 10.5f));
    Element gif = ui.components().create(
        "gifviewer", ui,
        Props{}
            .set("src", "assets/images/bamboo-garden.gif")
            .set("width", 360.0)
            .set("height", 128.0)
            .set("fit", "cover")
            .set("radius", 14.0)
            .set("background", "#080C14"));
    col.child(std::move(gif));

    // Static chrome lives on the wrapper; the scrolling viewport itself stays
    // a flat opaque box so the renderer can reuse its shifted retained pixels.
    Element wrap = div().w(px(400.0f)).h(px(920.0f)).rounded(18.0f).clip()
                       .border(1.0f, rgb(0x263149)).bg(rgb(0x0C111B));
    wrap.child(std::move(col));
    return wrap;
}

Element build_center(Ui& ui) {
    const Theme& th = ui.theme();
    const float t = lab_off(128) ? 0.0f : ui.state().get_float("lab_t", 0.0f);
    Element center = div().flex_col().gap(10.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));

    center.child(build_hero(ui, t));

    Element lower = div().flex().gap(10.0f).w(pct(100.0f)).h(px(344.0f)).min_h(px(0.0f));

    // Code editor.
    Element editor_card = div().flex_col().gap(6.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                              .p(10.0f).rounded(16.0f).bg(rgb(0x0C111B))
                              .border(1.0f, th.border).clip();
    editor_card.child(card_title(ui, "Code editor", 13.0f));
    static const char* kCode =
        "#include <bamboo/bamboo.hpp>\n"
        "using namespace bamboo;\n\n"
        "// Effects Lab: heavy stress view\n"
        "Element build(Ui& ui) {\n"
        "    Element root = div().flex_col().size_full();\n"
        "    root.child(build_hero(ui));\n"
        "    return root;\n"
        "}\n";
    code_editor::CodeEditorProps ep;
    ep.name = "effects_lab_editor";
    ep.value = kCode;
    ep.size = 12.0f;
    ep.syntax = "cpp";
    ep.whitespace = code_editor::WhitespaceMode::Selection;
    ep.radius = 10.0f;
    Element editor_host = div().w(pct(100.0f)).grow(1.0f).basis(px(0.0f)).min_h(px(0.0f))
                              .rounded(10.0f).clip().border(1.0f, th.border);
    editor_host.child(code_editor::build(ui, ep));
    editor_card.child(std::move(editor_host));
    lower.child(std::move(editor_card));

    // Markdown reading view.
    Element md_card = div().flex_col().gap(6.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                          .p(10.0f).rounded(16.0f).bg(rgb(0x0C111B))
                          .border(1.0f, th.border).clip();
    md_card.child(card_title(ui, "Markdown", 13.0f));
    static const char* kDoc = R"md(## Stress report

Texto con **negrita**, *cursiva*, `código`, ~~tachado~~ y una tabla:

| Sistema | Estado |
| :-- | :-- |
| Blur cache | activo |
| Glass | refractando |
| Grain | 30 Hz |

> [!tip] Todo junto
> Este documento convive con glass, vibrancy, grain, border beam y un
> terminal PTY en la misma ventana.

```cpp
auto fx = effects::liquid_glass(panel, LiquidGlass{});
```

Matemática $E = mc^2$ y una lista:

- [x] 25 componentes
- [x] efectos pesados
- [ ] bajar el frame time
)md";
    markdown::ViewProps mv;
    mv.source = kDoc;
    mv.key = "lab_md_center";
    mv.scroll = true;
    mv.typography.size = 11.5f;
    mv.typography.line_height = 1.45f;
    mv.typography.block_gap = 8.0f;
    Element md_view = markdown::view(ui, mv);
    md_view.grow(1.0f).basis(px(0.0f)).min_h(px(0.0f)).w(pct(100.0f));
    md_card.child(std::move(md_view));
    lower.child(std::move(md_card));

    center.child(std::move(lower));
    return center;
}

} // namespace

Element build(Ui& ui) {
    const Theme& th = ui.theme();

    // Background motion is paint-only (loop clips sampled by advance_motion).
    // A rebuild loop is only armed for profiling when BAMBOO_LAB_TICK is set.
    const bool animate = !lab_off(128) && ui.state().get_bool("lab_animate", true);
    static const bool force_rebuild_loop = std::getenv("BAMBOO_LAB_TICK") != nullptr;
    if (force_rebuild_loop && animate && ui.state().get_int("lab_anim_running", 0) == 0) {
        ui.state().set_int("lab_anim_running", 1);
        ui.schedule_after(0.0f, [&ui]() { lab_tick(ui); });
    } else if ((!animate || !force_rebuild_loop) &&
               ui.state().get_int("lab_anim_running", 0) != 0) {
        ui.state().set_int("lab_anim_running", 0);
    }

    Element root = div().flex_col().size_full().bg(th.bg);

    titlebar::TitlebarProps tb;
    tb.title = "BamboUI · Effects Lab";
    tb.height = 38.0f;
    tb.background = "#0A0E17";
    tb.text_color = "#DCE6FF";
    root.child(titlebar::build(tb, ui));

    Element body = div().flex().gap(12.0f).w(pct(100.0f)).h(px(920.0f)).px(12.0f).pt(10.0f);
    body.child(build_left_column(ui));
    body.child(build_center(ui));
    body.child(build_right_column(ui));
    root.child(std::move(body));

    if (overlay::open(ui, "lab_modal")) {
        root.child(build_overlay_modal(ui));
    }
    return root;
}

} // namespace effects_lab
