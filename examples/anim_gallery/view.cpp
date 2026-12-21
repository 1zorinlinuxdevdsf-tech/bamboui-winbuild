#include "view.hpp"

#include <bamboo/anim/Motion.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace bamboo;

namespace anim_gallery {
namespace {

// Named layout/chrome constants: animation metadata comes from clip JSONs.
constexpr float kBasePadding = 18.0f;
constexpr float kBaseGap = 12.0f;
constexpr float kPanelPad = 12.0f;
constexpr float kPanelGap = 10.0f;
constexpr float kCardWidth = 388.0f;
constexpr float kCardPad = 12.0f;
constexpr float kCardGap = 5.0f;
constexpr float kPreviewH = 66.0f;
constexpr float kSwatchW = 92.0f;
constexpr float kSwatchH = 28.0f;
constexpr float kTitleSize = 22.0f;
constexpr float kSubtitleSize = 12.0f;
constexpr float kBodySize = 12.0f;
constexpr float kSmallSize = 11.0f;
constexpr float kTinySize = 10.0f;
constexpr float kReplayHeight = 26.0f;
constexpr float kReplayPadX = 10.0f;
constexpr float kRealControlWidth = 190.0f;
constexpr float kEditorHeight = 250.0f;
constexpr float kEditorWidth = 360.0f;
constexpr float kAutoInterval = 0.9f;
constexpr double kMsPerSecond = 1000.0;

constexpr std::string_view kTitle = "BamboUI · Galería de animaciones";
constexpr std::string_view kReplay = "Reproducir";
constexpr std::string_view kAllScopes = "Todos";
constexpr std::string_view kAutoOn = "Auto-play: ON";
constexpr std::string_view kAutoOff = "Auto-play: OFF";
constexpr std::string_view kRealTitle = "Componentes reales · interacción (hover, press, click, toggle, caret)";
constexpr std::string_view kRealButton = "Button real";
constexpr std::string_view kRealCheckbox = "Checkbox (estado)";
constexpr std::string_view kRealSwitch = "Switch (estado)";
constexpr std::string_view kRealSlider = "Slider (estado + thumb)";
constexpr std::string_view kRealInput = "Input (hover + entrada)";
constexpr std::string_view kRealEditor = "CodeEditor (caret + caret_line + loop)";
constexpr std::string_view kInputPlaceholder = "Escribe aquí…";
constexpr std::string_view kHint =
    "Pasa el cursor, pulsa o haz click en la muestra de color; «Reproducir» lanza una pasada manual.";

constexpr std::string_view kKeyFilter = "anim_gallery.filter";
constexpr std::string_view kKeyAuto = "anim_gallery.auto";
constexpr std::string_view kKeyTick = "anim_gallery.tick";
constexpr std::string_view kKeyAutoMs = "anim_gallery.auto_ms";
constexpr std::string_view kKeyCheckbox = "anim_gallery.checkbox";
constexpr std::string_view kKeySwitch = "anim_gallery.switch";
constexpr std::string_view kKeySlider = "anim_gallery.slider";
constexpr std::string_view kKeyInput = "anim_gallery.input";
constexpr std::string_view kKeyEditor = "anim_gallery.editor";

constexpr std::string_view kThemeSurfaceAlt = "surface_alt";
constexpr std::string_view kThemeSurface = "surface";
constexpr std::string_view kThemeFg = "fg";
constexpr std::string_view kThemeMuted = "fg_muted";
constexpr std::string_view kThemePrimary = "primary";
constexpr std::string_view kThemePrimaryFg = "primary_fg";

constexpr std::string_view kSampleCode =
    "// Edita o mueve el caret con las flechas\n"
    "int sum(int a, int b) {\n"
    "    return a + b;\n";

std::string_view trigger_es(std::string_view trigger) {
    if (trigger == "hover") return "hover";
    if (trigger == "press") return "press";
    if (trigger == "click") return "click";
    if (trigger == "toggle") return "toggle";
    if (trigger == "loop") return "loop";
    if (trigger == "enter") return "entrada";
    if (trigger == "exit") return "salida";
    if (trigger == "state") return "estado";
    return "manual";
}

std::string inspiration_label(const std::string& text) {
    const size_t sep = text.find(" — ");
    return sep == std::string::npos ? text : text.substr(0, sep);
}

std::string channels_text(const anim::Clip& clip) {
    std::string out;
    for (const anim::Channel& channel : clip.channels) {
        if (!out.empty()) out += ", ";
        out += channel.name;
    }
    return out;
}

Element label(Ui& ui, std::string_view value, float size, Color color,
              bool wrap = false) {
    (void)ui;
    Element el = text(std::string(value));
    el.text_size(size)
        .text_color(color)
        .text_selectable(false)
        .line_clamp(0);
    el.text_wrap(wrap ? TextWrap::Wrap : TextWrap::NoWrap);
    return el;
}

Element action_button(Ui& ui, std::string_view value, float height,
                      float font_size, std::string_view bg, std::string_view fg) {
    Props props;
    props.set("value", std::string(value))
        .set("size", double(font_size))
        .set("height", double(height))
        .set("padding_x", double(kReplayPadX))
        .set("compact", true)
        .set("fit_content", true)
        .set("border", false)
        .set("background", std::string(bg))
        .set("text_color", std::string(fg))
        .set("hover_background", std::string(kThemeSurfaceAlt))
        .set("hover_text_color", std::string(kThemeFg));
    return ui.components().create("button", ui, props);
}

void gallery_tick(Ui& ui) {
    if (!ui.state().get_bool(kKeyAuto, false)) return;
    ui.state().set_int(kKeyTick, ui.state().get_int(kKeyTick, 0) + 1);
    ui.request_repaint();
    ui.schedule_after(kAutoInterval, [&ui] { gallery_tick(ui); });
}

int g_applied_tick = -1;

Element build_card(Ui& ui, const anim::Clip& clip, bool auto_fire) {
    const Theme& th = ui.theme();
    const std::string scope_name = clip.scope == "global" ? std::string("global")
                                                          : clip.scope;
    const std::string player_component = clip.scope == "global" ? "gallery" : clip.scope;
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;
    const std::string_view trigger_label = trigger_es(trigger);

    Element card = div()
                       .flex_col()
                       .w(px(kCardWidth))
                       .shrink(0.0f)
                       .gap(kCardGap)
                       .p(kCardPad)
                       .rounded_md()
                       .bg(th.surface)
                       .border(1.0f, th.border);

    card.child(label(ui, clip.id, kBodySize, th.fg, false));
    card.child(label(ui, clip.description, kSmallSize, th.fg_muted, true));

    const int ms = int(std::lround(double(clip.duration) * kMsPerSecond));
    std::string meta = std::string(trigger_label) + " · " + std::to_string(ms) +
                       " ms · " + channels_text(clip);
    card.child(label(ui, meta, kTinySize, th.fg_muted, false));

    if (!clip.inspiration.empty()) {
        card.child(label(ui, "inspiración: " + inspiration_label(clip.inspiration),
                         kTinySize, th.fg_muted, false));
    }

    // Preview: swatch (hover style) > inner (manual replay player) > fill
    // (real trigger player). Both layers animate from the same clip data.
    Element swatch = div()
                         .w(pct(100.0f))
                         .h(px(kPreviewH))
                         .flex()
                         .items_center()
                         .justify_center()
                         .rounded_sm()
                         .bg(th.surface_alt)
                         .border(1.0f, th.border);
    Style hover_style = swatch.style();
    hover_style.bg = mix(th.surface_alt, th.primary, 0.16f);
    hover_style.border_color = th.primary;
    swatch.hover_style(hover_style);

    Element inner = div()
                        .flex()
                        .items_center()
                        .justify_center()
                        .w(px(kSwatchW))
                        .h(px(kSwatchH));
    Element fill = div()
                       .w(px(kSwatchW))
                       .h(px(kSwatchH))
                       .rounded_sm()
                       .bg(mix(th.primary, th.surface, 0.12f));
    inner.child(fill);
    swatch.child(inner);

    const std::string role = "gallery:" + clip.id;
    bool uses_hover_style = false;
    if (ui.anim().live()) {
        if (trigger == "hover") {
            if (clip.paints_motion()) {
                anim::motion_hover(ui, fill, player_component, role, clip.id);
            } else {
                swatch.hover_transition(clip.id);
                uses_hover_style = true;
            }
        } else if (trigger == "press") {
            anim::motion_press(ui, fill, player_component, role, clip.id);
        } else if (trigger == "click") {
            anim::motion_click(ui, fill, player_component, role, clip.id, false);
        } else if (trigger == "toggle") {
            anim::motion_click(ui, fill, player_component, role, clip.id, true);
        } else if (trigger == "loop") {
            anim::motion_loop(ui, fill, player_component, role, clip.id);
        } else if (trigger == "enter") {
            anim::motion_enter(ui, fill, player_component, role, clip.id);
        }
    }
    (void)uses_hover_style;

    // Manual one-shot player on the inner layer: Replay and auto-play drive it.
    const AnimStep replay = anim::motion_manual(ui, inner, player_component,
                                                "replay:" + clip.id, clip.id);
    const std::string replay_key = replay.key();
    if (!replay_key.empty() && auto_fire) {
        ui.anim().snap(replay_key, 0.0f);
        ui.anim().set_target(replay_key, 1.0f);
    }

    card.child(swatch);

    if (!replay_key.empty()) {
        Element replay_btn = action_button(ui, kReplay, kReplayHeight, kSmallSize,
                                           kThemeSurfaceAlt, kThemeFg);
        replay_btn.on_click([&ui, replay_key] {
            ui.anim().snap(replay_key, 0.0f);
            ui.anim().set_target(replay_key, 1.0f);
            ui.request_repaint();
        });
        card.child(replay_btn);
    }
    (void)scope_name;
    return card;
}

Element build_real_components(Ui& ui) {
    const Theme& th = ui.theme();
    Element panel = div()
                        .flex_col()
                        .w(pct(100.0f))
                        .gap(kPanelGap)
                        .p(kPanelPad)
                        .rounded_md()
                        .bg(th.surface)
                        .border(1.0f, th.border);
    panel.child(label(ui, kRealTitle, kSubtitleSize, th.fg, false));

    Element row = div().flex().wrap().items_center().gap(kPanelGap).w(pct(100.0f));

    // Button via registry: generic hover_transition + hover + press + click.
    Element real_button = ui.components().create(
        "button", ui, Props{}.set("value", std::string(kRealButton)).set("fit_content", true));
    row.child(real_button);

    // Checkbox controlled by Ui::state(); tick clip + hover/press generic.
    const bool checked = ui.state().get_bool(kKeyCheckbox, false);
    Element cb = ui.components().create(
        "checkbox", ui, Props{}.set("checked", checked).set("size", 20.0));
    cb.on_click([&ui] {
        ui.state().set_bool(kKeyCheckbox, !ui.state().get_bool(kKeyCheckbox, false));
    });
    Element cb_cell = div().flex().items_center().gap(kCardGap)
                          .child(cb)
                          .child(label(ui, kRealCheckbox, kSmallSize, th.fg_muted, false));
    row.child(cb_cell);

    // Switch controlled by Ui::state(); thumb state clip + hover/press.
    const bool on = ui.state().get_bool(kKeySwitch, true);
    Element sw = ui.components().create("switch", ui, Props{}.set("checked", on));
    sw.on_click([&ui] {
        ui.state().set_bool(kKeySwitch, !ui.state().get_bool(kKeySwitch, true));
    });
    Element sw_cell = div().flex().items_center().gap(kCardGap)
                          .child(sw)
                          .child(label(ui, kRealSwitch, kSmallSize, th.fg_muted, false));
    row.child(sw_cell);

    // Slider controlled by Ui::state(); thumb glide + hover/press thumb clips.
    const double slider_value = double(ui.state().get_float(kKeySlider, 40.0f));
    Element slider = ui.components().create(
        "slider", ui,
        Props{}.set("value", slider_value).set("min", 0.0).set("max", 100.0)
            .set("width", double(kRealControlWidth)).set("height", 26.0));
    slider.on_drag([&ui](float normalized) {
        ui.state().set_float(kKeySlider, std::clamp(normalized, 0.0f, 1.0f) * 100.0f);
    });
    Element sl_cell = div().flex().flex_col().gap(kCardGap)
                          .child(slider)
                          .child(label(ui, kRealSlider, kSmallSize, th.fg_muted, false));
    row.child(sl_cell);

    // Input: editable with state binding by name + hover/enter generic clips.
    Element input = ui.components().create(
        "input", ui,
        Props{}.set("name", std::string(kKeyInput))
            .set("value", ui.state().get_string(kKeyInput, ""))
            .set("placeholder", std::string(kInputPlaceholder))
            .set("width", double(kRealControlWidth)));
    Element in_cell = div().flex().flex_col().gap(kCardGap)
                          .child(input)
                          .child(label(ui, kRealInput, kSmallSize, th.fg_muted, false));
    row.child(in_cell);

    panel.child(row);

    // CodeEditor: caret/caret_line slides, caret_loop pulse and enter reveal.
    Element editor_holder = div()
                                .flex_col()
                                .gap(kCardGap)
                                .w(px(kEditorWidth))
                                .h(px(kEditorHeight));
    Element editor = ui.components().create(
        "code_editor", ui,
        Props{}.set("name", std::string(kKeyEditor))
            .set("value", std::string(kSampleCode))
            .set("caret_animation", 1.0)
            .set("caret_line_animation", 1.0));
    editor.grow(1.0f).w(pct(100.0f));
    editor_holder.child(label(ui, kRealEditor, kSmallSize, th.fg_muted, false));
    editor_holder.child(editor);
    panel.child(editor_holder);
    return panel;
}

} // namespace

Element build(Ui& ui) {
    const Theme& th = ui.theme();
    const std::vector<const anim::Clip*> clips = ui.anim().clips();

    const bool autoplay = ui.state().get_bool(kKeyAuto, false);
    const int tick = ui.state().get_int(kKeyTick, 0);
    const bool auto_fire = autoplay && tick != g_applied_tick;
    if (auto_fire) g_applied_tick = tick;

    Element root = ui.components().create(
        "base", ui,
        Props{}.set("padding", double(kBasePadding)).set("gap", double(kBaseGap)));

    // Header.
    root.child(label(ui, kTitle, kTitleSize, th.fg, false));
    std::set<std::string, std::less<>> scope_set;
    for (const anim::Clip* clip : clips) scope_set.insert(clip->scope);
    std::string subtitle = std::to_string(clips.size()) + " clips · " +
                           std::to_string(scope_set.size()) + " ámbitos · datos desde animations/*.json";
    root.child(label(ui, subtitle, kSubtitleSize, th.fg_muted, true));
    root.child(label(ui, kHint, kSmallSize, th.fg_muted, true));

    // Global controls.
    Element controls = div().flex().wrap().items_center().gap(kPanelGap).w(pct(100.0f));
    Element auto_btn = action_button(ui, autoplay ? kAutoOn : kAutoOff, kReplayHeight + 2.0f,
                                     kBodySize,
                                     autoplay ? kThemePrimary : kThemeSurfaceAlt,
                                     autoplay ? kThemePrimaryFg : kThemeFg);
    auto_btn.on_click([&ui] {
        const bool next = !ui.state().get_bool(kKeyAuto, false);
        ui.state().set_bool(kKeyAuto, next);
        if (next) {
            g_applied_tick = -1;
            ui.state().set_int(kKeyTick, ui.state().get_int(kKeyTick, 0) + 1);
            ui.schedule_after(kAutoInterval, [&ui] { gallery_tick(ui); });
        }
        ui.request_repaint();
    });
    controls.child(auto_btn);
    root.child(controls);

    // Scope tabs (from clip data).
    std::string filter = ui.state().get_string(kKeyFilter, std::string(kAllScopes));
    Element tabs = div().flex().wrap().items_center().gap(kCardGap).w(pct(100.0f));
    auto add_tab = [&](std::string_view name, bool active) {
        Element tab = action_button(ui, name, kReplayHeight, kSmallSize,
                                    active ? kThemePrimary : kThemeSurface,
                                    active ? kThemePrimaryFg : kThemeMuted);
        std::string value(name);
        tab.on_click([&ui, value] {
            ui.state().set_string(kKeyFilter, value);
            ui.request_repaint();
        });
        tabs.child(tab);
    };
    add_tab(kAllScopes, filter == kAllScopes);
    for (const std::string& scope : scope_set) add_tab(scope, filter == scope);
    root.child(tabs);

    // Real components strip.
    root.child(build_real_components(ui));

    // Cards for the filtered clips.
    Element grid = div().flex().wrap().gap(kBaseGap).w(pct(100.0f));
    size_t shown = 0;
    for (const anim::Clip* clip : clips) {
        if (filter != kAllScopes && clip->scope != filter) continue;
        grid.child(build_card(ui, *clip, auto_fire));
        ++shown;
    }
    root.child(grid);

    return root;
}

} // namespace anim_gallery
