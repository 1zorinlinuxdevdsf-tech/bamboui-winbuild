#include "view.hpp"

#include <bamboo/anim/Motion.hpp>

#include <algorithm>
#include <cmath>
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
constexpr float kPreviewH = 82.0f;
constexpr float kTitleSize = 22.0f;
constexpr float kSubtitleSize = 12.0f;
constexpr float kBodySize = 12.0f;
constexpr float kSmallSize = 11.0f;
constexpr float kTinySize = 10.0f;
constexpr float kPreviewTextSize = 14.0f;
constexpr float kReplayHeight = 26.0f;
constexpr float kReplayPadX = 10.0f;
constexpr float kRealControlWidth = 190.0f;
constexpr float kEditorHeight = 250.0f;
constexpr float kEditorWidth = 360.0f;
constexpr float kAutoInterval = 0.9f;
constexpr double kMsPerSecond = 1000.0;

// Preview object geometry (logical px). Shared tokens keep every archetype
// on the same visual scale and avoid magic numbers inside builders.
constexpr float kLineH = 4.0f;
constexpr float kLineHair = 3.0f;
constexpr float kTinyGap = 3.0f;
constexpr float kSmallGap = 5.0f;
constexpr float kTinyRadius = 2.0f;
constexpr float kThinBorder = 1.0f;
constexpr float kMediumBorder = 1.5f;
constexpr float kThickBorder = 2.0f;
constexpr float kHorizMargin = 0.5f;

constexpr float kWindowW = 190.0f;
constexpr float kWindowH = 56.0f;
constexpr float kWindowPad = 7.0f;
constexpr float kWindowStripH = 12.0f;
constexpr float kWindowDot = 4.0f;

constexpr float kButtonW = 92.0f;
constexpr float kButtonH = 28.0f;

constexpr float kCheckboxSize = 22.0f;
constexpr float kTickSize = 12.0f;
constexpr float kBoxRadius = 5.0f;
constexpr float kTickRadius = 3.0f;

constexpr float kSwitchW = 52.0f;
constexpr float kSwitchH = 28.0f;
constexpr float kSwitchInset = 4.0f;
constexpr float kSwitchThumb = 20.0f;

constexpr float kSliderW = 190.0f;
constexpr float kSliderH = 28.0f;
constexpr float kSliderTrackH = 4.0f;
constexpr float kSliderThumb = 16.0f;

constexpr float kFieldW = 190.0f;
constexpr float kFieldH = 30.0f;
constexpr float kMultiH = 54.0f;
constexpr float kFieldPad = 8.0f;


constexpr float kMenuW = 156.0f;
constexpr float kMenuPad = 5.0f;
constexpr float kMenuRowH = 15.0f;
constexpr float kMenuIcon = 6.0f;
constexpr float kMenuRowPad = 4.0f;
constexpr float kMenuTextW = 82.0f;
constexpr float kMenuTextStep = 11.0f;

constexpr float kOverlayW = 172.0f;
constexpr float kOverlayH = 56.0f;
constexpr float kOverlayPad = 9.0f;
constexpr float kOverlayClose = 6.0f;

constexpr float kTooltipW = 108.0f;
constexpr float kTooltipH = 26.0f;

constexpr float kDropW = 166.0f;
constexpr float kDropH = 54.0f;
constexpr float kDropDash = 6.0f;
constexpr float kDropDashGap = 4.0f;
constexpr float kDropItemW = 58.0f;
constexpr float kDropItemH = 22.0f;
constexpr float kDropItemBarW = 32.0f;

constexpr float kCodeW = 190.0f;
constexpr float kCodeH = 62.0f;
constexpr float kCodePad = 6.0f;
constexpr float kCodeRowH = 12.0f;
constexpr float kCodeRowGap = 3.0f;
constexpr float kCodeNumW = 6.0f;
constexpr float kCodeCaretW = 2.0f;
constexpr float kCodeCaretH = 13.0f;
constexpr float kCodeBar1 = 76.0f;
constexpr float kCodeBar2 = 96.0f;
constexpr float kCodeBar3 = 64.0f;

constexpr float kResizeW = 22.0f;
constexpr float kResizeH = 54.0f;
constexpr float kResizeDot = 5.0f;
constexpr float kResizeDotGap = 4.0f;

constexpr float kScrollW = 172.0f;
constexpr float kScrollH = 56.0f;
constexpr float kScrollPad = 6.0f;
constexpr float kScrollbarW = 4.0f;
constexpr float kScrollThumbH = 18.0f;
constexpr float kScrollBarsW = 122.0f;

constexpr float kTermW = 190.0f;
constexpr float kTermH = 54.0f;
constexpr float kTermPad = 7.0f;
constexpr float kTermCursorW = 6.0f;
constexpr float kTermCursorH = 11.0f;

constexpr float kPanelW = 172.0f;
constexpr float kPanelH = 54.0f;
constexpr float kObjectPanelPad = 8.0f;
constexpr float kPanelBarW = 74.0f;

constexpr float kColorW = 158.0f;
constexpr float kColorH = 54.0f;
constexpr float kColorPad = 7.0f;
constexpr float kColorField = 38.0f;
constexpr float kSwatchSize = 15.0f;
constexpr float kSwatchesW = 44.0f;

constexpr float kIconBox = 26.0f;
constexpr float kIconCore = 10.0f;
constexpr float kShapeDia = 34.0f;

constexpr float kMediaW = 172.0f;
constexpr float kMediaH = 54.0f;
constexpr float kMediaSun = 8.0f;
constexpr float kMediaSunInset = 6.0f;
constexpr float kBadgePad = 3.0f;

constexpr float kDocW = 172.0f;
constexpr float kDocH = 58.0f;
constexpr float kDocPad = 8.0f;
constexpr float kDocTitleW = 82.0f;
constexpr float kDocTitleH = 6.0f;
constexpr float kDocBullet = 4.0f;

constexpr float kTitlebarW = 190.0f;
constexpr float kTitlebarH = 26.0f;
constexpr float kTitlebarPad = 6.0f;
constexpr float kTitlebarTextW = 46.0f;
constexpr float kTitleButton = 8.0f;
constexpr float kTitleButtonGap = 4.0f;
constexpr float kTitleMinBarW = 6.0f;
constexpr float kTitleMinBarH = 2.0f;

constexpr float kGlobalCardW = 150.0f;
constexpr float kGlobalCardH = 42.0f;
constexpr float kGlobalCardPad = 8.0f;
constexpr float kGlobalRowGap = 5.0f;
constexpr float kGlobalRowDot = 5.0f;
constexpr float kGlobalRowBarStep = 12.0f;
constexpr float kGlobalBarBaseW = 86.0f;
constexpr float kThinkingDot = 8.0f;
constexpr float kThinkingLineW = 62.0f;
constexpr float kTapTokenSize = 34.0f;
constexpr float kTapTokenCore = 10.0f;
constexpr float kShakeW = 150.0f;
constexpr float kShakeH = 38.0f;
constexpr float kShakeDot = 7.0f;
constexpr float kShakeBarW = 86.0f;
constexpr float kDriftFieldW = 420.0f;
constexpr float kDriftFieldH = 220.0f;
constexpr float kDriftBlob = 64.0f;
constexpr float kDriftBlobSmall = 34.0f;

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
    "Cada tarjeta muestra el objeto de su componente/ámbito con el clip real aplicado: "
    "pasá el cursor, pulsá, hacé click o usá «Reproducir».";

// Short labels used inside preview objects (all centralized here).
constexpr std::string_view kPreviewButton = "Botón";
constexpr std::string_view kPreviewInput = "Escribe…";
constexpr std::string_view kPreviewSelect = "Seleccionar…";
constexpr std::string_view kPreviewChevron = "v";
constexpr std::string_view kPreviewTooltip = "Tooltip";
constexpr std::string_view kPreviewTextLine = "Texto de ejemplo";
constexpr std::string_view kPreviewGif = "GIF";
constexpr std::string_view kPreviewLive = "LIVE";
constexpr std::string_view kPreviewTerminal = "$ build";
constexpr std::string_view kPreviewTerminalOk = "ok";
constexpr std::string_view kPreviewAlert = "Error";
constexpr std::string_view kPreviewTitleText = "Ventana";

constexpr std::string_view kKeyFilter = "anim_gallery.filter";
constexpr std::string_view kKeyAuto = "anim_gallery.auto";
constexpr std::string_view kKeyTick = "anim_gallery.tick";
constexpr std::string_view kKeyCheckbox = "anim_gallery.checkbox";
constexpr std::string_view kKeySwitch = "anim_gallery.switch";
constexpr std::string_view kKeySlider = "anim_gallery.slider";
constexpr std::string_view kKeyInput = "anim_gallery.input";
constexpr std::string_view kKeyEditor = "anim_gallery.editor";
constexpr std::string_view kKeyStatePrefix = "anim_gallery.state.";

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

// ── Declarative preview mapping ─────────────────────────────────────────────
// One archetype per component scope. A new clip dropped into animations/<scope>/
// inherits this preview automatically: no clip-id list lives in this file.
enum class PreviewKind {
    Generic,
    Base,
    Button,
    Checkbox,
    Switch,
    Slider,
    Input,
    MultilineInput,
    Text,
    Select,
    ContextMenu,
    Overlay,
    Tooltip,
    DragDrop,
    CodeEditor,
    Resize,
    Scroll,
    Terminal,
    Effects,
    Containers,
    ColorPicker,
    Icon,
    Shapes,
    Image,
    Gif,
    DynamicImage,
    Markdown,
    Titlebar,
};

struct ScopePreview {
    std::string_view scope;
    PreviewKind kind;
};

constexpr ScopePreview kScopePreviews[] = {
    {"base", PreviewKind::Base},
    {"button", PreviewKind::Button},
    {"checkbox", PreviewKind::Checkbox},
    {"code_editor", PreviewKind::CodeEditor},
    {"colorpicker", PreviewKind::ColorPicker},
    {"containers", PreviewKind::Containers},
    {"contextmenu", PreviewKind::ContextMenu},
    {"dragdrop", PreviewKind::DragDrop},
    {"dynamicimage", PreviewKind::DynamicImage},
    {"effects", PreviewKind::Effects},
    {"gifviewer", PreviewKind::Gif},
    {"icon", PreviewKind::Icon},
    {"imagecontainer", PreviewKind::Image},
    {"input", PreviewKind::Input},
    {"markdown", PreviewKind::Markdown},
    {"multilineinput", PreviewKind::MultilineInput},
    {"overlay", PreviewKind::Overlay},
    {"resize", PreviewKind::Resize},
    {"scroll", PreviewKind::Scroll},
    {"select", PreviewKind::Select},
    {"shapes", PreviewKind::Shapes},
    {"slider", PreviewKind::Slider},
    {"switch", PreviewKind::Switch},
    {"terminal", PreviewKind::Terminal},
    {"text", PreviewKind::Text},
    {"titlebar", PreviewKind::Titlebar},
    {"tooltip", PreviewKind::Tooltip},
};

PreviewKind preview_kind_for(std::string_view scope) {
    for (const ScopePreview& entry : kScopePreviews) {
        if (entry.scope == scope) return entry.kind;
    }
    return PreviewKind::Generic;
}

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

bool clip_has_channel(const anim::Clip& clip, std::string_view name) {
    return clip.channel(name) != nullptr;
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

Element preview_text(Ui& ui, std::string_view value, float size, Color color) {
    Element el = label(ui, value, size, color, false);
    el.line_clamp(1);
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

// ── Preview primitives ──────────────────────────────────────────────────────
Element fill_box(float w, float h, float radius, Color color) {
    Element el = div();
    el.w(px(w)).h(px(h)).rounded(radius).bg(color).shrink(0.0f);
    return el;
}

Element line_bar(float w, float h, Color color) {
    Element el = div();
    el.w(px(w)).h(px(h)).rounded(std::max(1.0f, h * kHorizMargin)).bg(color).shrink(0.0f);
    return el;
}

Element dot(float d, Color color) {
    Element el = div();
    el.w(px(d)).h(px(d)).rounded_full().bg(color).shrink(0.0f);
    return el;
}

Color muted_bar(const Theme& th, float amount) {
    return mix(th.fg_muted, th.surface, amount);
}

std::vector<RectPaint> dashed_outline(float w, float h, Color color) {
    std::vector<RectPaint> rects;
    const float thick = kThinBorder;
    for (float x = 0.0f; x < w; x += kDropDash + kDropDashGap) {
        const float len = std::min(kDropDash, w - x);
        rects.push_back(RectPaint{Rect{x, 0.0f, len, thick}, color});
        rects.push_back(RectPaint{Rect{x, h - thick, len, thick}, color});
    }
    for (float y = 0.0f; y < h; y += kDropDash + kDropDashGap) {
        const float len = std::min(kDropDash, h - y);
        rects.push_back(RectPaint{Rect{0.0f, y, thick, len}, color});
        rects.push_back(RectPaint{Rect{w - thick, y, thick, len}, color});
    }
    return rects;
}

struct PreviewObject {
    Element object;
    Element actor;
};

// ── Global archetypes (derived from role / trigger / channels) ──────────────
PreviewObject build_global_preview(Ui& ui, const anim::Clip& clip) {
    const Theme& th = ui.theme();
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;

    // Stacked rows: any global entrance (fade/pop/stagger) uses the list motif.
    if (clip.role == "enter" || trigger == "enter") {
        Element list = div();
        list.flex_col().w(px(kGlobalCardW)).p(kGlobalCardPad).gap(kGlobalRowGap)
            .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        for (int i = 0; i < 3; ++i) {
            Element row = div();
            row.flex_row().items_center().gap(kGlobalRowGap);
            row.child(dot(kGlobalRowDot, th.primary));
            row.child(line_bar(kGlobalBarBaseW - float(i) * kGlobalRowBarStep,
                               kLineH, muted_bar(th, 0.45f - 0.1f * float(i))));
            list.child(row);
        }
        return {list, list};
    }

    // Hover style transition: clip only carries the curve (no paint channels).
    if (clip.role == "transition" || (trigger == "hover" && !clip.paints_motion())) {
        Element card = div();
        card.flex_col().w(px(kGlobalCardW)).h(px(kGlobalCardH)).p(kGlobalCardPad)
            .gap(kGlobalRowGap).rounded_md().bg(th.surface_alt)
            .border(kThinBorder, th.border).shrink(0.0f);
        card.child(line_bar(kGlobalBarBaseW * 0.7f, kLineH, th.fg_muted));
        card.child(line_bar(kGlobalBarBaseW, kLineH, muted_bar(th, 0.35f)));
        return {card, card};
    }

    // Two-axis drift: large patterned field so the real offsets stay visible.
    if (trigger == "loop" && clip_has_channel(clip, "offset_x") &&
        clip_has_channel(clip, "offset_y")) {
        Element field = div();
        field.w(px(kDriftFieldW)).h(px(kDriftFieldH)).shrink(0.0f);
        const Color c1 = with_alpha(th.primary, 0.25f);
        const Color c2 = with_alpha(th.success, 0.20f);
        const Color c3 = with_alpha(th.danger, 0.15f);
        Element a = div();
        a.absolute().left(kDriftFieldW * 0.22f).top(kDriftFieldH * 0.20f)
            .w(px(kDriftBlob)).h(px(kDriftBlob)).rounded_full()
            .bg_gradient(c1, with_alpha(th.primary, 0.0f), 35.0f);
        Element b = div();
        b.absolute().left(kDriftFieldW * 0.58f).top(kDriftFieldH * 0.48f)
            .w(px(kDriftBlobSmall)).h(px(kDriftBlobSmall)).rounded_full()
            .bg_gradient(c2, with_alpha(th.success, 0.0f), 35.0f);
        Element c = div();
        c.absolute().left(kDriftFieldW * 0.42f).top(kDriftFieldH * 0.62f)
            .w(px(kDriftBlob * 0.6f)).h(px(kDriftBlob * 0.6f)).rounded_full()
            .bg_gradient(c3, with_alpha(th.danger, 0.0f), 35.0f);
        field.child(a);
        field.child(b);
        field.child(c);
        return {field, field};
    }

    // Shake: click pulse with horizontal offset => validation error box.
    if (trigger == "click" && clip_has_channel(clip, "offset_x")) {
        Element alert = div();
        alert.flex_row().items_center().w(px(kShakeW)).h(px(kShakeH))
            .px(kGlobalCardPad).gap(kGlobalRowGap).rounded_md()
            .bg(mix(th.surface_alt, th.danger, 0.16f))
            .border(kThinBorder, mix(th.border, th.danger, 0.5f)).shrink(0.0f);
        alert.child(dot(kShakeDot, th.danger));
        alert.child(preview_text(ui, kPreviewAlert, kTinySize, th.danger));
        alert.child(line_bar(kShakeBarW - kShakeDot, kLineH, muted_bar(th, 0.35f)));
        return {alert, alert};
    }

    // Click tap pop: round touch-token target.
    if (trigger == "click") {
        Element token = div();
        token.flex().items_center().justify_center().w(px(kTapTokenSize))
            .h(px(kTapTokenSize)).rounded_full()
            .bg(mix(th.surface_alt, th.primary, 0.22f))
            .border(kThinBorder, th.primary).shrink(0.0f);
        token.child(dot(kTapTokenCore, th.primary));
        return {token, token};
    }

    // Global state/loop thinking motif: dots + label bar pulsing.
    if (clip.role == "state" || trigger == "loop") {
        Element row = div();
        row.flex_row().items_center().gap(kSmallGap).shrink(0.0f);
        if (clip.role == "state") {
            row.child(dot(kThinkingDot, th.primary));
            row.child(dot(kThinkingDot, mix(th.primary, th.surface, 0.3f)));
            row.child(dot(kThinkingDot, mix(th.primary, th.surface, 0.55f)));
            row.child(line_bar(kThinkingLineW, kLineH, th.fg_muted));
            return {row, row};
        }
        Element card = div();
        card.flex().items_center().justify_center().w(px(kGlobalCardW)).h(px(kGlobalCardH))
            .rounded_md().bg(mix(th.surface_alt, th.primary, 0.18f))
            .border(kThinBorder, mix(th.border, th.primary, 0.4f)).shrink(0.0f);
        card.child(line_bar(kGlobalBarBaseW, kLineH, th.primary));
        return {card, card};
    }

    // Hover lift on a small card.
    if (trigger == "hover") {
        Element card = div();
        card.flex_col().w(px(kGlobalCardW)).h(px(kGlobalCardH)).p(kGlobalCardPad)
            .gap(kGlobalRowGap).rounded_md().bg(th.surface).border(kThinBorder, th.border)
            .shrink(0.0f);
        card.child(line_bar(kGlobalBarBaseW * 0.75f, kLineH, th.fg));
        card.child(line_bar(kGlobalBarBaseW, kLineH, muted_bar(th, 0.4f)));
        return {card, card};
    }

    Element fallback = div();
    fallback.flex().items_center().justify_center().w(px(kGlobalCardW)).h(px(kGlobalCardH))
        .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
    fallback.child(line_bar(kGlobalBarBaseW, kLineH, th.fg_muted));
    return {fallback, fallback};
}

// ── Per-scope preview objects ───────────────────────────────────────────────
PreviewObject build_preview_object(Ui& ui, const anim::Clip& clip,
                                   const AnimStep& state_step) {
    const Theme& th = ui.theme();
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;
    if (clip.scope == "global") return build_global_preview(ui, clip);

    const PreviewKind kind = preview_kind_for(clip.scope);
    const auto state_t = [&]() {
        return std::clamp(state_step.t(), 0.0f, 1.0f);
    };

    switch (kind) {
    case PreviewKind::Base: {
        Element win = div();
        win.flex_col().w(px(kWindowW)).h(px(kWindowH)).rounded_sm().bg(th.surface)
            .border(kThinBorder, th.border).clip().shrink(0.0f);
        Element strip = div();
        strip.flex_row().items_center().w(pct(100.0f)).h(px(kWindowStripH))
            .px(kWindowPad).gap(kTinyGap).bg(th.surface_alt).shrink(0.0f);
        strip.child(dot(kWindowDot, th.danger));
        strip.child(dot(kWindowDot, th.primary));
        strip.child(dot(kWindowDot, th.fg_muted));
        win.child(strip);
        Element body = div();
        body.flex_col().p(kWindowPad).gap(kSmallGap).grow(1.0f);
        body.child(line_bar(kWindowW * 0.62f, kLineH, th.fg_muted));
        body.child(line_bar(kWindowW * 0.42f, kLineH, muted_bar(th, 0.45f)));
        win.child(body);
        return {win, win};
    }
    case PreviewKind::Button: {
        Element pill = div();
        pill.flex().items_center().justify_center().w(px(kButtonW)).h(px(kButtonH))
            .rounded_full().bg(th.primary)
            .border(kThinBorder, mix(th.primary, th.fg, 0.18f)).shrink(0.0f);
        pill.child(preview_text(ui, kPreviewButton, kSmallSize, th.primary_fg));
        return {pill, pill};
    }
    case PreviewKind::Checkbox: {
        const bool is_state = trigger == "state";
        const float t = is_state ? state_t() : 1.0f;
        const float tick_scale = is_state ? state_step.channel("scale", 1.0f) : 1.0f;
        Element box = div();
        box.flex().items_center().justify_center().w(px(kCheckboxSize)).h(px(kCheckboxSize))
            .rounded(kBoxRadius).bg(th.surface)
            .border(kMediumBorder, mix(th.border, th.primary, t)).shrink(0.0f);
        Element tick = div();
        tick.w(px(kTickSize)).h(px(kTickSize))
            .polygon_points({{2.0f, 6.2f}, {4.8f, 9.0f}, {10.2f, 3.0f}, {11.4f, 4.2f},
                             {4.8f, 11.0f}, {0.8f, 7.0f}},
                            th.primary, kTickRadius * 0.5f)
            .opacity(t).anim_scale(tick_scale > 0.0f ? tick_scale : 1.0f).shrink(0.0f);
        box.child(tick);
        return {box, is_state ? tick : box};
    }
    case PreviewKind::Switch: {
        const float t = trigger == "state" ? state_t() : 1.0f;
        Element track = div();
        track.w(px(kSwitchW)).h(px(kSwitchH)).rounded_full()
            .bg(mix(th.surface_alt, th.primary, t))
            .border(kThinBorder, mix(th.border, th.primary, t)).shrink(0.0f);
        const float travel = kSwitchW - 2.0f * kSwitchInset - kSwitchThumb;
        Element thumb = div();
        thumb.absolute()
            .left(kSwitchInset + t * travel)
            .top((kSwitchH - kSwitchThumb) * kHorizMargin)
            .w(px(kSwitchThumb)).h(px(kSwitchThumb)).rounded_full()
            .bg(mix(th.fg, th.primary_fg, t)).shrink(0.0f);
        track.child(thumb);
        return {track, track};
    }
    case PreviewKind::Slider: {
        const float t = trigger == "state" ? state_t() : 1.0f;
        Element root = div();
        root.w(px(kSliderW)).h(px(kSliderH)).shrink(0.0f);
        const float track_top = (kSliderH - kSliderTrackH) * kHorizMargin;
        Element track = div();
        track.absolute().left(0.0f).top(track_top).w(px(kSliderW))
            .h(px(kSliderTrackH)).rounded(kSliderTrackH * kHorizMargin).bg(th.surface_alt);
        Element fill = div();
        fill.absolute().left(0.0f).top(track_top)
            .w(px(std::max(kSliderTrackH, t * kSliderW))).h(px(kSliderTrackH))
            .rounded(kSliderTrackH * kHorizMargin).bg(th.primary);
        Element thumb = div();
        thumb.absolute()
            .left(t * (kSliderW - kSliderThumb))
            .top((kSliderH - kSliderThumb) * kHorizMargin)
            .w(px(kSliderThumb)).h(px(kSliderThumb)).rounded_full().bg(th.fg)
            .border(kThinBorder, th.border);
        root.child(track);
        root.child(fill);
        root.child(thumb);
        return {root, thumb};
    }
    case PreviewKind::Input: {
        Element field = div();
        field.flex().items_center().w(px(kFieldW)).h(px(kFieldH)).px(kFieldPad)
            .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        field.child(preview_text(ui, kPreviewInput, kSmallSize, th.fg_muted));
        return {field, field};
    }
    case PreviewKind::MultilineInput: {
        Element area = div();
        area.flex_col().w(px(kFieldW)).h(px(kMultiH)).p(kFieldPad).gap(kSmallGap)
            .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        const float w = kFieldW - 2.0f * kFieldPad;
        area.child(line_bar(w * 0.82f, kLineH, muted_bar(th, 0.25f)));
        area.child(line_bar(w * 0.64f, kLineH, muted_bar(th, 0.4f)));
        area.child(line_bar(w * 0.72f, kLineH, muted_bar(th, 0.55f)));
        return {area, area};
    }
    case PreviewKind::Text: {
        Element el = preview_text(ui, kPreviewTextLine, kPreviewTextSize, th.fg);
        return {el, el};
    }
    case PreviewKind::Select: {
        Element field = div();
        field.flex().items_center().w(px(kFieldW)).h(px(kFieldH)).px(kFieldPad)
            .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        field.child(preview_text(ui, kPreviewSelect, kSmallSize, th.fg_muted));
        field.child(spacer());
        field.child(preview_text(ui, kPreviewChevron, kSmallSize, th.fg_muted));
        return {field, field};
    }
    case PreviewKind::ContextMenu: {
        Element panel = div();
        panel.flex_col().w(px(kMenuW)).p(kMenuPad).gap(kTinyGap)
            .rounded_sm().bg(th.surface).border(kThinBorder, th.border).shrink(0.0f);
        for (int i = 0; i < 3; ++i) {
            Element row = div();
            const bool active = i == 0;
            row.flex_row().items_center().gap(kSmallGap).w(pct(100.0f))
                .h(px(kMenuRowH)).px(kMenuRowPad).rounded(kTinyRadius)
                .bg(active ? mix(th.surface_alt, th.primary, 0.22f) : colors::transparent)
                .shrink(0.0f);
            row.child(fill_box(kMenuIcon, kMenuIcon, kTinyRadius,
                               mix(th.fg_muted, th.surface, active ? 0.15f : 0.45f)));
            row.child(line_bar(std::max(kLineH, kMenuTextW - float(i) * kMenuTextStep),
                               kLineH, active ? th.fg : muted_bar(th, 0.4f)));
            panel.child(row);
        }
        return {panel, panel};
    }
    case PreviewKind::Overlay: {
        Element panel = div();
        panel.flex_col().w(px(kOverlayW)).h(px(kOverlayH)).p(kOverlayPad)
            .gap(kSmallGap).rounded_md().bg(th.surface)
            .border(kThinBorder, mix(th.border, th.primary, 0.35f)).shrink(0.0f);
        Element head = div();
        head.flex_row().items_center().gap(kSmallGap);
        head.child(line_bar(kOverlayW * 0.34f, kLineH * 1.5f, th.fg));
        head.child(spacer());
        head.child(dot(kOverlayClose, th.fg_muted));
        panel.child(head);
        panel.child(line_bar(kOverlayW - 2.0f * kOverlayPad, kLineH, muted_bar(th, 0.3f)));
        panel.child(line_bar((kOverlayW - 2.0f * kOverlayPad) * 0.66f, kLineH,
                             muted_bar(th, 0.48f)));
        return {panel, panel};
    }
    case PreviewKind::Tooltip: {
        Element tip = div();
        tip.flex().items_center().justify_center().w(px(kTooltipW)).h(px(kTooltipH))
            .rounded_sm().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        tip.child(preview_text(ui, kPreviewTooltip, kTinySize, th.fg));
        return {tip, tip};
    }
    case PreviewKind::DragDrop: {
        Element zone = div();
        zone.flex().items_center().justify_center().w(px(kDropW)).h(px(kDropH))
            .rounded_md().bg(mix(th.surface_alt, th.surface, 0.35f)).shrink(0.0f);
        zone.paint_rects(dashed_outline(kDropW, kDropH, mix(th.primary, th.border, 0.3f)));
        Element item = div();
        item.flex().items_center().justify_center().w(px(kDropItemW)).h(px(kDropItemH))
            .rounded_sm().bg(mix(th.primary, th.surface, 0.35f))
            .border(kThinBorder, th.primary).shrink(0.0f);
        item.child(line_bar(kDropItemBarW, kLineH, th.primary_fg));
        zone.child(item);
        return {zone, zone};
    }
    case PreviewKind::CodeEditor: {
        const Color editor_bg = th.editor_bg.visible() ? th.editor_bg : th.surface;
        const Color keyword = th.syntax_keyword.visible() ? th.syntax_keyword : th.primary;
        const Color string_c = th.syntax_string.visible() ? th.syntax_string : th.success;
        Element ed = div();
        ed.w(px(kCodeW)).h(px(kCodeH)).rounded_sm().bg(editor_bg)
            .border(kThinBorder, th.border).clip().shrink(0.0f);
        Element code = div();
        code.flex_col().p(kCodePad).gap(kCodeRowGap);
        const float widths[3] = {kCodeBar1, kCodeBar2, kCodeBar3};
        const Color colors[3] = {keyword, string_c, muted_bar(th, 0.3f)};
        for (int i = 0; i < 3; ++i) {
            Element row = div();
            row.flex_row().items_center().gap(kSmallGap).h(px(kCodeRowH));
            row.child(line_bar(kCodeNumW, kLineHair, muted_bar(th, 0.5f)));
            row.child(line_bar(widths[i], kLineH, colors[i]));
            code.child(row);
        }
        ed.child(code);
        const float gutter_x = kCodePad + kCodeNumW + kSmallGap;
        float caret_x = gutter_x + (kCodeW - gutter_x - kCodePad) * 0.55f;
        const float caret_y = kCodePad + (kCodeRowH + kCodeRowGap) +
                              (kCodeRowH - kCodeCaretH) * kHorizMargin;
        if (trigger == "state") {
            const float t = state_t();
            caret_x = gutter_x + t * (kCodeW - gutter_x - kCodeCaretW - kCodePad);
        }
        Element caret = div();
        caret.absolute().left(caret_x).top(caret_y)
            .w(px(kCodeCaretW)).h(px(kCodeCaretH)).rounded(kThinBorder).bg(th.fg);
        ed.child(caret);
        const bool caret_actor = trigger == "state" || trigger == "loop";
        return {ed, caret_actor ? caret : ed};
    }
    case PreviewKind::Resize: {
        Element handle = div();
        handle.flex_col().items_center().justify_center().w(px(kResizeW)).h(px(kResizeH))
            .gap(kResizeDotGap).rounded_sm().bg(mix(th.surface_alt, th.surface, 0.35f))
            .shrink(0.0f);
        handle.child(dot(kResizeDot, th.fg_muted));
        handle.child(dot(kResizeDot, th.fg_muted));
        handle.child(dot(kResizeDot, th.fg_muted));
        return {handle, handle};
    }
    case PreviewKind::Scroll: {
        Element frame = div();
        frame.flex_row().w(px(kScrollW)).h(px(kScrollH)).p(kScrollPad)
            .gap(kSmallGap).rounded_sm().bg(th.surface_alt)
            .border(kThinBorder, th.border).shrink(0.0f);
        Element bars = div();
        bars.flex_col().grow(1.0f).gap(kSmallGap);
        bars.child(line_bar(kScrollBarsW, kLineH, muted_bar(th, 0.25f)));
        bars.child(line_bar(kScrollBarsW * 0.8f, kLineH, muted_bar(th, 0.38f)));
        bars.child(line_bar(kScrollBarsW * 0.92f, kLineH, muted_bar(th, 0.5f)));
        bars.child(line_bar(kScrollBarsW * 0.62f, kLineH, muted_bar(th, 0.6f)));
        frame.child(bars);
        Element track = div();
        track.w(px(kScrollbarW)).h(px(kScrollH - 2.0f * kScrollPad - 2.0f * kThinBorder))
            .rounded(kScrollbarW * kHorizMargin).bg(th.border).shrink(0.0f);
        track.child(div().w(px(kScrollbarW)).h(px(kScrollThumbH))
                        .rounded(kScrollbarW * kHorizMargin).bg(th.fg_muted));
        frame.child(track);
        return {frame, frame};
    }
    case PreviewKind::Terminal: {
        Element term = div();
        term.flex_col().w(px(kTermW)).h(px(kTermH)).p(kTermPad).gap(kSmallGap)
            .rounded_sm().bg(th.bg).border(kThinBorder, th.border).shrink(0.0f);
        term.child(preview_text(ui, kPreviewTerminal, kTinySize, th.fg_muted));
        Element row = div();
        row.flex_row().items_center().gap(kTinyGap);
        row.child(preview_text(ui, kPreviewTerminalOk, kTinySize, th.success));
        Element cursor = div();
        cursor.w(px(kTermCursorW)).h(px(kTermCursorH)).rounded(kThinBorder).bg(th.success)
            .shrink(0.0f);
        row.child(cursor);
        term.child(row);
        return {term, trigger == "loop" ? cursor : term};
    }
    case PreviewKind::Effects: {
        Element glass = div();
        glass.flex().items_center().justify_center().w(px(kPanelW)).h(px(kPanelH))
            .rounded_md()
            .bg_gradient(mix(th.primary, th.surface, 0.42f),
                         mix(th.surface_alt, th.surface, 0.15f), 35.0f)
            .border(kThinBorder, mix(th.primary, th.border, 0.4f)).shrink(0.0f);
        glass.child(line_bar(kPanelBarW, kLineH, mix(th.fg, th.primary, 0.35f)));
        return {glass, glass};
    }
    case PreviewKind::Containers: {
        Element panel = div();
        panel.flex_col().w(px(kPanelW)).h(px(kPanelH)).p(kPanelPad).gap(kSmallGap)
            .rounded_md().bg(th.surface_alt).border(kThinBorder, th.border).shrink(0.0f);
        panel.child(line_bar(kPanelW * 0.45f, kLineH, th.fg));
        panel.child(line_bar(kPanelW - 2.0f * kPanelPad, kLineH, muted_bar(th, 0.35f)));
        panel.child(line_bar((kPanelW - 2.0f * kObjectPanelPad) * 0.7f, kLineH, muted_bar(th, 0.5f)));
        return {panel, panel};
    }
    case PreviewKind::ColorPicker: {
        Element panel = div();
        panel.flex_row().items_center().w(px(kColorW)).h(px(kColorH)).p(kColorPad)
            .gap(kColorPad).rounded_sm().bg(th.surface)
            .border(kThinBorder, th.border).shrink(0.0f);
        Element field = div();
        field.w(px(kColorField)).h(px(kColorField)).rounded_sm()
            .bg_gradient(mix(th.primary, th.surface, 0.25f),
                         mix(th.surface_alt, th.surface, 0.2f), 45.0f)
            .border(kThinBorder, th.border).shrink(0.0f);
        panel.child(field);
        Element swatches = div();
        swatches.flex().wrap().gap(kTinyGap).w(px(kSwatchesW));
        const Color palette[4] = {
            th.primary, th.success, th.danger, mix(th.fg_muted, th.surface, 0.25f)};
        for (const Color& c : palette) {
            swatches.child(fill_box(kSwatchSize, kSwatchSize, kTinyRadius, c));
        }
        panel.child(swatches);
        return {panel, trigger == "click" ? swatches : panel};
    }
    case PreviewKind::Icon: {
        Element ico = div();
        ico.flex().items_center().justify_center().w(px(kIconBox)).h(px(kIconBox))
            .rounded_md().bg(mix(th.primary, th.surface, 0.3f))
            .border(kThinBorder, th.primary).shrink(0.0f);
        ico.child(fill_box(kIconCore, kIconCore, kTickRadius, th.primary_fg));
        return {ico, ico};
    }
    case PreviewKind::Shapes: {
        Element shape = div();
        shape.w(px(kShapeDia)).h(px(kShapeDia)).rounded_full()
            .bg(mix(th.primary, th.surface, 0.15f))
            .border(kThickBorder, th.primary).shrink(0.0f);
        return {shape, shape};
    }
    case PreviewKind::Image:
    case PreviewKind::Gif:
    case PreviewKind::DynamicImage: {
        Element frame = div();
        frame.w(px(kMediaW)).h(px(kMediaH)).rounded_sm().clip()
            .bg_gradient(mix(th.primary, th.surface, 0.45f),
                         mix(th.success, th.surface, 0.55f), 25.0f)
            .border(kThinBorder, th.border).shrink(0.0f);
        Element sun = div();
        sun.absolute().right(kMediaSunInset).top(kMediaSunInset)
            .w(px(kMediaSun)).h(px(kMediaSun)).rounded_full()
            .bg(mix(th.fg, th.primary, 0.25f));
        frame.child(sun);
        if (kind != PreviewKind::Image) {
            Element badge = div();
            badge.absolute().left(kMediaSunInset).bottom(kMediaSunInset)
                .px(kBadgePad).rounded(kTinyRadius).bg(th.surface);
            badge.child(preview_text(ui, kind == PreviewKind::Gif ? kPreviewGif : kPreviewLive,
                                     kTinySize, kind == PreviewKind::Gif ? th.primary : th.success));
            frame.child(badge);
        }
        return {frame, frame};
    }
    case PreviewKind::Markdown: {
        Element doc = div();
        doc.flex_col().w(px(kDocW)).h(px(kDocH)).p(kDocPad).gap(kSmallGap)
            .rounded_sm().bg(th.surface).border(kThinBorder, th.border).shrink(0.0f);
        doc.child(line_bar(kDocTitleW, kDocTitleH, th.fg));
        const float body_w = kDocW - 2.0f * kDocPad;
        doc.child(line_bar(body_w * 0.92f, kLineH, muted_bar(th, 0.3f)));
        doc.child(line_bar(body_w * 0.7f, kLineH, muted_bar(th, 0.42f)));
        Element bullet = div();
        bullet.flex_row().items_center().gap(kSmallGap);
        bullet.child(dot(kDocBullet, th.primary));
        bullet.child(line_bar(body_w * 0.6f, kLineH, muted_bar(th, 0.35f)));
        doc.child(bullet);
        return {doc, doc};
    }
    case PreviewKind::Titlebar: {
        Element bar = div();
        bar.flex_row().items_center().w(px(kTitlebarW)).h(px(kTitlebarH))
            .px(kTitlebarPad).rounded_sm().bg(th.surface_alt)
            .border(kThinBorder, th.border).shrink(0.0f);
        bar.child(preview_text(ui, kPreviewTitleText, kTinySize, th.fg_muted));
        bar.child(spacer());
        Element controls = div();
        controls.flex_row().items_center().gap(kTitleButtonGap).h(px(kTitleButton));
        Element min_btn = div();
        min_btn.flex().items_center().justify_center().w(px(kTitleButton)).h(px(kTitleButton));
        min_btn.child(div().w(px(kTitleMinBarW)).h(px(kTitleMinBarH)).bg(th.fg_muted));
        controls.child(min_btn);
        Element max_btn = div();
        max_btn.w(px(kTitleButton)).h(px(kTitleButton)).rounded(kTinyRadius)
            .border(kThinBorder, th.fg_muted);
        controls.child(max_btn);
        Element close_btn = div();
        close_btn.w(px(kTitleButton)).h(px(kTitleButton)).rounded(kTinyRadius).bg(th.danger);
        controls.child(close_btn);
        bar.child(controls);
        const bool controls_actor = trigger == "hover" || trigger == "press";
        return {bar, controls_actor ? controls : bar};
    }
    case PreviewKind::Generic:
    default: {
        Element tile = div();
        tile.flex_col().items_center().justify_center().w(px(kGlobalCardW)).h(px(kGlobalCardH))
            .gap(kSmallGap).rounded_md().bg(th.surface_alt)
            .border(kThinBorder, th.primary).shrink(0.0f);
        tile.child(dot(kTinyGap + 2.0f, th.primary));
        tile.child(line_bar(kGlobalBarBaseW * 0.7f, kLineH, muted_bar(th, 0.4f)));
        return {tile, tile};
    }
    }
}

Element build_card(Ui& ui, const anim::Clip& clip, bool auto_fire) {
    const Theme& th = ui.theme();
    const std::string player_component = clip.scope == "global" ? "gallery" : clip.scope;
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;
    const std::string_view trigger_label = trigger_es(trigger);
    const bool is_state = trigger == "state";
    const bool is_exit = trigger == "exit";
    const bool driven = is_state || is_exit;

    Element card = div();
    card.flex_col().w(px(kCardWidth)).shrink(0.0f).gap(kCardGap).p(kCardPad)
        .rounded_md().bg(th.surface).border(kThinBorder, th.border);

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

    // State clips are geometry-driven: the state player advances each rebuild
    // and the preview object places its tick/thumb/caret at t.
    const std::string state_key = std::string(kKeyStatePrefix) + clip.id;
    std::string state_anim_key;
    AnimStep state_step(1.0f);
    bool state_on = is_state;  // state starts active; exit starts visible (t=0)
    if (driven) {
        state_on = ui.state().get_bool(state_key, is_state);
        if (auto_fire && !state_on) {
            ui.state().set_bool(state_key, true);
            state_on = true;
        }
        if (ui.anim().live()) {
            const std::string player_role =
                std::string(is_state ? "state:" : "exit:") + clip.id;
            state_step = ui.anim().play(player_component, player_role, clip.id,
                                        state_on ? 1.0f : 0.0f);
            state_anim_key = state_step.key();
            if (auto_fire && !state_anim_key.empty()) {
                ui.anim().snap(state_anim_key, 0.0f);
                ui.anim().set_target(state_anim_key, 1.0f);
                state_step = ui.anim().sample(state_anim_key);
            }
        }
    }

    // Stage: hover target + clipped frame. The object inside is the visual
    // representative of the clip scope (checkbox box, menu, editor, ...).
    Element swatch = div();
    swatch.flex().items_center().justify_center().w(pct(100.0f)).h(px(kPreviewH))
        .rounded_sm().bg(th.surface_alt).border(kThinBorder, th.border)
        .clip().shrink(0.0f);
    Style hover_style = swatch.style();
    hover_style.bg = mix(th.surface_alt, th.primary, 0.16f);
    hover_style.border_color = th.primary;
    swatch.hover_style(hover_style);

    Element inner = div();
    inner.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
    PreviewObject preview = build_preview_object(ui, clip, state_step);
    inner.child(preview.object);
    if (is_exit) {
        // Exit clips publish absolute channels over their phase; drive them on
        // the inner layer so the object is visible at rest (t=0) and dismisses
        // itself when played.
        const float phase = std::clamp(state_step.t(), 0.0f, 1.0f);
        inner.opacity(clip.sample("opacity", phase, 1.0f));
        inner.anim_scale(clip.sample("scale", phase, 1.0f));
        inner.anim_offset(clip.sample("offset_x", phase, 0.0f),
                          clip.sample("offset_y", phase, 0.0f));
    }
    swatch.child(inner);

    const std::string role = "gallery:" + clip.id;
    std::string replay_key = driven ? state_anim_key : std::string{};
    if (driven) {
        swatch.cursor(Cursor::Hand);
        swatch.on_click([&ui, state_key, state_on] {
            ui.state().set_bool(state_key, !state_on);
            ui.request_repaint();
        });
    } else {
        if (ui.anim().live()) {
            if (trigger == "hover") {
                if (clip.paints_motion()) {
                    anim::motion_hover(ui, preview.actor, player_component, role, clip.id);
                } else {
                    swatch.hover_transition(clip.id);
                }
            } else if (trigger == "press") {
                anim::motion_press(ui, preview.actor, player_component, role, clip.id);
            } else if (trigger == "click") {
                anim::motion_click(ui, preview.actor, player_component, role, clip.id, false);
            } else if (trigger == "toggle") {
                anim::motion_click(ui, preview.actor, player_component, role, clip.id, true);
            } else if (trigger == "loop") {
                anim::motion_loop(ui, preview.actor, player_component, role, clip.id);
            } else if (trigger == "enter") {
                anim::motion_enter(ui, preview.actor, player_component, role, clip.id);
            }
        }
        // Manual one-shot player on the inner layer: Replay and auto-play.
        const AnimStep replay = anim::motion_manual(ui, inner, player_component,
                                                    "replay:" + clip.id, clip.id);
        replay_key = replay.key();
        if (!replay_key.empty() && auto_fire) {
            ui.anim().snap(replay_key, 0.0f);
            ui.anim().set_target(replay_key, 1.0f);
        }
    }

    card.child(swatch);

    if (!replay_key.empty()) {
        Element replay_btn = action_button(ui, kReplay, kReplayHeight, kSmallSize,
                                           kThemeSurfaceAlt, kThemeFg);
        replay_btn.on_click([&ui, replay_key, driven, state_key] {
            ui.anim().snap(replay_key, 0.0f);
            ui.anim().set_target(replay_key, 1.0f);
            if (driven) ui.state().set_bool(state_key, true);
            ui.request_repaint();
        });
        card.child(replay_btn);
    }
    return card;
}

Element build_real_components(Ui& ui) {
    const Theme& th = ui.theme();
    Element panel = div();
    panel.flex_col().w(pct(100.0f)).gap(kPanelGap).p(kPanelPad).rounded_md()
        .bg(th.surface).border(kThinBorder, th.border);
    panel.child(label(ui, kRealTitle, kSubtitleSize, th.fg, false));

    Element row = div();
    row.flex().wrap().items_center().gap(kPanelGap).w(pct(100.0f));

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
    Element cb_cell = div();
    cb_cell.flex().items_center().gap(kCardGap).child(cb)
        .child(label(ui, kRealCheckbox, kSmallSize, th.fg_muted, false));
    row.child(cb_cell);

    // Switch controlled by Ui::state(); thumb state clip + hover/press.
    const bool on = ui.state().get_bool(kKeySwitch, true);
    Element sw = ui.components().create("switch", ui, Props{}.set("checked", on));
    sw.on_click([&ui] {
        ui.state().set_bool(kKeySwitch, !ui.state().get_bool(kKeySwitch, true));
    });
    Element sw_cell = div();
    sw_cell.flex().items_center().gap(kCardGap).child(sw)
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
    Element sl_cell = div();
    sl_cell.flex().flex_col().gap(kCardGap).child(slider)
        .child(label(ui, kRealSlider, kSmallSize, th.fg_muted, false));
    row.child(sl_cell);

    // Input: editable with state binding by name + hover/enter generic clips.
    Element input = ui.components().create(
        "input", ui,
        Props{}.set("name", std::string(kKeyInput))
            .set("value", ui.state().get_string(kKeyInput, ""))
            .set("placeholder", std::string(kInputPlaceholder))
            .set("width", double(kRealControlWidth)));
    Element in_cell = div();
    in_cell.flex().flex_col().gap(kCardGap).child(input)
        .child(label(ui, kRealInput, kSmallSize, th.fg_muted, false));
    row.child(in_cell);

    panel.child(row);

    // CodeEditor: caret/caret_line slides, caret_loop pulse and enter reveal.
    Element editor_holder = div();
    editor_holder.flex_col().gap(kCardGap).w(px(kEditorWidth)).h(px(kEditorHeight));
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
    Element controls = div();
    controls.flex().wrap().items_center().gap(kPanelGap).w(pct(100.0f));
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
    Element tabs = div();
    tabs.flex().wrap().items_center().gap(kCardGap).w(pct(100.0f));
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
    Element grid = div();
    grid.flex().wrap().gap(kBaseGap).w(pct(100.0f));
    for (const anim::Clip* clip : clips) {
        if (filter != kAllScopes && clip->scope != filter) continue;
        grid.child(build_card(ui, *clip, auto_fire));
    }
    root.child(grid);

    return root;
}

} // namespace anim_gallery
