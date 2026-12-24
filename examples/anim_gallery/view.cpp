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

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>
#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/paint_visibility.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/ui/layout.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace bamboo;

namespace anim_gallery {

Theme theme() {
    using namespace palette;
    Theme t = Theme::dark();
    t.bg = rgb(kBlack);
    t.surface = rgb(kSurface);
    t.surface_alt = rgb(kSurfaceHigh);
    t.fg = rgb(kText);
    t.fg_muted = rgb(kTextMuted);
    t.border = rgb(kBorder);
    t.primary = rgb(kText);
    t.primary_fg = rgb(kBlack);
    t.danger = rgb(kTextMuted);
    t.success = rgb(kTextMuted);
    t.editor_bg = rgb(kSurface);
    t.indent_guide = rgba(kBorder, 150);
    t.syntax_keyword = rgb(kText);
    t.syntax_string = rgb(kTextMuted);
    t.syntax_comment = rgb(kTextDim);
    t.syntax_function = rgb(kText);
    t.syntax_variable = rgb(kText);
    t.syntax_type = rgb(kText);
    t.syntax_number = rgb(kTextMuted);
    t.syntax_operator = rgb(kTextMuted);
    t.syntax_punctuation = rgb(kTextDim);
    t.syntax_property = rgb(kText);
    t.syntax_class = rgb(kText);
    t.syntax_constant = rgb(kTextMuted);
    t.syntax_parameter = rgb(kTextMuted);
    t.syntax_tag = rgb(kText);
    t.syntax_attribute = rgb(kTextMuted);
    t.terminal_ansi = {
        rgb(kSurfaceAlt), rgb(kTextMuted), rgb(kText), rgb(kText),
        rgb(kTextDim), rgb(kTextMuted), rgb(kWhite), rgb(kText),
        rgb(kTextDim), rgb(kTextMuted), rgb(kText), rgb(kWhite),
        rgb(kTextMuted), rgb(kTextMuted), rgb(kTextMuted), rgb(kWhite)};
    t.shadow_color = rgba(kBlack, 160);
    t.scrollbar_thumb = with_alpha(rgb(kTextDim), 0.9f);
    t.scrollbar_thumb_hover = with_alpha(rgb(kTextMuted), 1.0f);
    t.scrollbar_track = colors::transparent;
    t.minimap_background = with_alpha(rgb(kSurfaceAlt), 0.8f);
    t.minimap_viewport = with_alpha(rgb(kTextDim), 0.7f);
    t.minimap_viewport_hover = with_alpha(rgb(kTextMuted), 0.85f);
    t.minimap_viewport_active = with_alpha(rgb(kTextMuted), 1.0f);
    t.minimap_viewport_border = with_alpha(rgb(kBorderStrong), 1.0f);
    t.radius_xs = 4.0f;
    t.radius_sm = 5.0f;
    t.radius_md = 7.0f;
    t.radius_lg = 9.0f;
    t.radius_xl = 11.0f;
    t.radius_panel = 8.0f;
    t.radius_input = 6.0f;
    t.font_size = 12.0f;
    t.line_height = 1.35f;
    t.space = 4.0f;
    return t;
}

namespace {

// ── Palette strings (derived from the single palette in view.hpp) ──────────
std::string hex(uint32_t value) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "#%06x", value & 0xFFFFFFu);
    return std::string(buf);
}

const std::string kCBlack = hex(palette::kBlack);
const std::string kCTransparent = "transparent";
const std::string kCSurface = hex(palette::kSurface);
const std::string kCSurfaceAlt = hex(palette::kSurfaceAlt);
const std::string kCSurfaceRaised = hex(palette::kSurfaceRaised);
const std::string kCSurfaceHigh = hex(palette::kSurfaceHigh);
const std::string kCBorder = hex(palette::kBorder);
const std::string kCBorderStrong = hex(palette::kBorderStrong);
const std::string kCText = hex(palette::kText);
const std::string kCMuted = hex(palette::kTextMuted);
const std::string kCDim = hex(palette::kTextDim);
const std::string kCWhite = hex(palette::kWhite);

// ── Layout / chrome constants ──────────────────────────────────────────────
constexpr float kPagePad = 20.0f;
constexpr float kPageGap = 12.0f;
constexpr float kHeaderGap = 10.0f;
constexpr float kTitleSize = 17.0f;
constexpr float kSubtitleSize = 10.5f;
constexpr float kTabHeight = 24.0f;
constexpr float kTabStripHeight = 30.0f;
constexpr float kTabFont = 10.5f;
constexpr float kTabPadX = 9.0f;
constexpr float kTabGap = 4.0f;
constexpr float kTabsScrollbar = 3.0f;
constexpr float kTabArrowSize = 22.0f;
constexpr float kTabArrowIcon = 11.0f;
constexpr float kTabScrollStep = 300.0f;
constexpr float kPanelPad = 12.0f;
constexpr float kPanelGap = 8.0f;
constexpr float kPanelHeaderSize = 11.5f;
constexpr float kPanelHintSize = 10.0f;
constexpr float kPanelControlH = 28.0f;
constexpr float kPanelCaptionSize = 9.5f;
constexpr float kPanelControlGap = 16.0f;
constexpr float kPanelColumnGap = 18.0f;
constexpr float kPanelEditorWidth = 380.0f;
constexpr float kPanelEditorHeight = 104.0f;
constexpr float kPanelSliderWidth = 200.0f;
constexpr float kPanelInputWidth = 210.0f;
constexpr float kGridGap = 12.0f;
constexpr int kGridCols = 3;
constexpr float kCardPad = 12.0f;
constexpr float kCardGap = 8.0f;
constexpr float kCardRadius = 10.0f;
constexpr float kCardHeaderH = 15.0f;
constexpr float kCardIdSize = 11.5f;
constexpr float kCardTriggerSize = 10.0f;
constexpr float kCardDescSize = 10.5f;
constexpr float kCardDescLeading = 1.34f;
constexpr int kCardDescLines = 4;
constexpr float kCardDescHeight = 57.0f;
constexpr float kCardStageH = 156.0f;
constexpr float kStagePad = 8.0f;
constexpr float kStageRadius = 7.0f;
constexpr float kCardInspSize = 10.0f;
constexpr float kCardInspH = 13.0f;
constexpr float kCardMetaSize = 10.0f;
constexpr float kCardFooterH = 24.0f;
constexpr float kReplayHeight = 24.0f;
constexpr float kReplayFont = 10.5f;
constexpr float kReplayPadX = 9.0f;
constexpr float kThinBorder = 1.0f;
constexpr float kRadiusSm = 5.0f;
constexpr float kRadiusMd = 7.0f;

// ── Real component preview dimensions (all fit the 156px stage) ────────────
constexpr float kPreviewInputWidth = 210.0f;
constexpr float kPreviewInputHeight = 34.0f;
constexpr float kPreviewMultiWidth = 240.0f;
constexpr float kPreviewMultiHeight = 88.0f;
constexpr float kPreviewCheckboxSize = 22.0f;
constexpr float kPreviewCheckboxRadius = 5.0f;
constexpr float kPreviewSwitchW = 38.0f;
constexpr float kPreviewSwitchH = 21.0f;
constexpr float kPreviewSliderWidth = 210.0f;
constexpr float kPreviewSliderHeight = 26.0f;
constexpr float kPreviewSliderTrack = 3.0f;
constexpr float kPreviewSliderThumb = 13.0f;
constexpr float kPreviewContainerWidth = 220.0f;
constexpr float kPreviewContainerHeight = 92.0f;
constexpr float kPreviewContainerPad = 12.0f;
constexpr float kPreviewContainerGap = 4.0f;
constexpr float kPreviewMenuWidth = 190.0f;
constexpr float kPreviewSelectWidth = 210.0f;
constexpr float kPreviewSelectHeight = 34.0f;
constexpr float kPreviewSelectText = 11.5f;
constexpr float kPreviewMenuItemH = 26.0f;
constexpr float kPreviewMenuItemSize = 11.5f;
constexpr float kPreviewMenuItemShortcut = 10.0f;
constexpr float kPreviewMenuPad = 4.0f;
constexpr float kPreviewMenuGap = 2.0f;
constexpr float kPreviewSeparatorH = 7.0f;
constexpr float kPreviewOverlayW = 250.0f;
constexpr float kPreviewOverlayH = 88.0f;
constexpr float kPreviewOverlayPad = 12.0f;
constexpr float kPreviewOverlayGap = 6.0f;
constexpr float kPreviewTooltipSize = 11.5f;
constexpr float kPreviewTextSize = 11.5f;
constexpr float kPreviewTextLineSize = 12.5f;
constexpr float kPreviewIconSize = 32.0f;
constexpr float kPreviewShapeSize = 38.0f;
constexpr float kPreviewMediaW = 236.0f;
constexpr float kPreviewMediaH = 104.0f;
constexpr float kPreviewScrollW = 250.0f;
constexpr float kPreviewScrollH = 108.0f;
constexpr float kPreviewScrollPad = 8.0f;
constexpr float kPreviewScrollGap = 4.0f;
constexpr int kPreviewScrollRows = 8;
constexpr float kPreviewScrollText = 11.0f;
constexpr float kPreviewTitlebarW = 360.0f;
constexpr float kPreviewTitlebarH = 32.0f;
constexpr float kPreviewResizeThickness = 22.0f;
constexpr float kPreviewEditorFont = 10.5f;
constexpr float kEditorPreviewHeight = 132.0f;
constexpr float kPreviewTerminalFont = 10.5f;
constexpr int kPreviewTerminalCols = 32;
constexpr int kPreviewTerminalRows = 5;
constexpr float kPreviewTerminalPad = 8.0f;
constexpr float kPreviewColorWidth = 236.0f;
constexpr float kPreviewBaseW = 220.0f;
constexpr float kPreviewBaseH = 104.0f;
constexpr float kPreviewGlobalPanelW = 230.0f;
constexpr float kPreviewGlobalPanelH = 86.0f;
constexpr float kPreviewThinkDot = 7.0f;
constexpr float kPreviewThinkRowW = 170.0f;
constexpr float kPreviewThinkRowH = 36.0f;
constexpr float kPreviewEffectW = 210.0f;
constexpr float kPreviewEffectH = 70.0f;
constexpr float kPreviewDriftDot = 14.0f;
constexpr float kPreviewDriftW = 160.0f;
constexpr float kPreviewDriftH = 90.0f;
constexpr float kPreviewResizeW = 260.0f;
constexpr float kPreviewResizeH = 96.0f;
constexpr float kPreviewResizeLineW = 1.0f;
constexpr float kPreviewResizeLineH = 44.0f;
constexpr float kPreviewDragW = 230.0f;
constexpr float kPreviewDragH = 88.0f;
constexpr float kPreviewErrorW = 230.0f;
constexpr float kPreviewErrorH = 78.0f;
constexpr float kPreviewBreatheW = 200.0f;
constexpr float kPreviewBreatheH = 78.0f;
constexpr float kPreviewLiftW = 210.0f;
constexpr float kPreviewLiftH = 82.0f;
constexpr float kPreviewHoverButtonH = 28.0f;
constexpr float kPreviewHoverButtonPad = 12.0f;
constexpr int kPreviewDriftFrames = 160;
constexpr int kPreviewDriftFrameH = 90;
constexpr float kReplayHold = 0.22f;
constexpr float kAutoInterval = 1.6f;
constexpr float kMsPerSecond = 1000.0f;

// ── Centralized UI strings ─────────────────────────────────────────────────
constexpr std::string_view kTitle = "Galería de animaciones";
constexpr std::string_view kReplay = "Reproducir";
constexpr std::string_view kAllScopes = "Todos";
constexpr std::string_view kAutoLabel = "Auto-play";
constexpr std::string_view kRealTitle = "Componentes reales";
constexpr std::string_view kRealHint = "hover · press · click · toggle · caret";
constexpr std::string_view kRealButton = "Botón";
constexpr std::string_view kRealEditorCaption = "code_editor · caret + loop";
constexpr std::string_view kInputPlaceholder = "Escribe…";
constexpr std::string_view kPreviewButton = "Botón real";
constexpr std::string_view kPreviewMultiline = "Varias líneas…";
constexpr std::string_view kPreviewTextLine = "Texto real de ejemplo";
constexpr std::string_view kPreviewSelect = "Seleccionar…";
constexpr std::string_view kMenuOptionA = "Nueva pestaña";
constexpr std::string_view kMenuOptionB = "Copiar";
constexpr std::string_view kMenuOptionC = "Eliminar";
constexpr std::string_view kMenuShortcutB = "Ctrl+C";
constexpr std::string_view kPreviewTooltip = "Tooltip real";
constexpr std::string_view kOverlayTitle = "Modal real";
constexpr std::string_view kOverlayAction = "Aceptar";
constexpr std::string_view kBaseTitle = "BambooUI";
constexpr std::string_view kBaseBody = "superficie raíz";
constexpr std::string_view kContainerTitle = "Panel real";
constexpr std::string_view kContainerBody = "Containers";
constexpr std::string_view kEffectsLabel = "Efecto real";
constexpr std::string_view kMarkdownSource =
    "# Documento real\n\n"
    "Texto **markdown** del componente.\n\n"
    "- Lista real\n"
    "- Segundo ítem";
constexpr std::string_view kTerminalCommand = "printf 'BambooUI\\nlisto\\n'";
constexpr std::string_view kTitlebarText = "Ventana real";
constexpr std::string_view kShakeLabel = "Error de validación";
constexpr std::string_view kThinkingLabel = "Pensando";
constexpr std::string_view kLiftLabel = "Levantar tarjeta";
constexpr std::string_view kHoverLabel = "Hover real";
constexpr std::string_view kTapLabel = "Tap real";
constexpr std::string_view kEnterLabel = "Fila real";
constexpr std::string_view kBreatheLabel = "Panel pulsante";
constexpr std::string_view kDragLabel = "Zona de drop";
constexpr std::string_view kScrollRowPrefix = "Fila ";
constexpr std::string_view kInspirationPrefix = "insp. ";
constexpr std::string_view kImageAsset = "assets/images/bamboo-garden.png";
constexpr std::string_view kGifAsset = "assets/images/bamboo-garden.gif";
constexpr std::string_view kIconAsset = "assets/icons/home.svg";
constexpr std::string_view kChevronSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
    "fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' "
    "stroke-linejoin='round'><path d='m6 9 6 6 6-6'/></svg>";
constexpr std::string_view kFallbackIconSvg =
    "<svg viewBox='0 0 24 24'><circle cx='12' cy='12' r='8'/></svg>";
constexpr std::string_view kChevronLeftSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
    "fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' "
    "stroke-linejoin='round'><path d='m15 18-6-6 6-6'/></svg>";
constexpr std::string_view kChevronRightSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
    "fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' "
    "stroke-linejoin='round'><path d='m9 18 6-6-6-6'/></svg>";

constexpr std::string_view kSampleCode =
    "// demo\n"
    "int sum(int a, int b) {\n"
    "    return a + b;\n"
    "}\n";

// ── State keys ─────────────────────────────────────────────────────────────
constexpr std::string_view kKeyFilter = "anim_gallery.filter";
constexpr std::string_view kKeyTabs = "anim_gallery.tabs";
constexpr std::string_view kKeyAuto = "anim_gallery.auto";
constexpr std::string_view kKeyAutoGen = "anim_gallery.auto.gen";
constexpr std::string_view kKeyTick = "anim_gallery.tick";
constexpr std::string_view kKeyCheckbox = "anim_gallery.panel.checkbox";
constexpr std::string_view kKeySwitch = "anim_gallery.panel.switch";
constexpr std::string_view kKeySlider = "anim_gallery.panel.slider";
constexpr std::string_view kKeyInput = "anim_gallery.panel.input";
constexpr std::string_view kKeyEditor = "anim_gallery.panel.editor";
constexpr std::string_view kKeyStatePrefix = "anim_gallery.state.";
constexpr std::string_view kKeyValuePrefix = "anim_gallery.value.";
constexpr std::string_view kKeyGenPrefix = "anim_gallery.gen.";
constexpr std::string_view kKeyDemoPrefix = "anim_gallery.demo.";
constexpr std::string_view kKeyNoncePrefix = "anim_gallery.nonce.";
constexpr std::string_view kKeyEditorCaretPrefix = "anim_gallery.caret.";
constexpr std::string_view kEditorNamePrefix = "gallery.editor.";
constexpr std::string_view kInputNamePrefix = "gallery.input.";
constexpr std::string_view kMultiNamePrefix = "gallery.multiline.";
constexpr std::string_view kTerminalNamePrefix = "gallery.terminal.";
constexpr std::string_view kSelectNamePrefix = "gallery.select.";
constexpr std::string_view kColorNamePrefix = "gallery.color.";
constexpr std::string_view kResizeKeyPrefix = "gallery.resize.";
constexpr std::string_view kScrollKeyPrefix = "gallery.scroll.";
constexpr std::string_view kDragKeyPrefix = "gallery.drag.";
constexpr std::string_view kOverlayKeyPrefix = "gallery.overlay.";
constexpr float kSliderMid = 50.0f;
constexpr float kSliderLow = 25.0f;
constexpr float kSliderHigh = 75.0f;
// Loops start slightly before entering the viewport; heavy loops (filters,
// backdrop-filter, layout) only run when actually visible and at paint_hz.
constexpr float kLoopVisibleMargin = 120.0f;

int g_applied_tick = -1;

// ── Small helpers ──────────────────────────────────────────────────────────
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
    if (clip.is_css()) {
        out = "css: ";
        bool first = true;
        for (const anim::CssProperty property : clip.css->properties()) {
            if (!first) out += ", ";
            first = false;
            out += anim::css_property_name(property);
        }
        return out;
    }
    for (const anim::Channel& channel : clip.channels) {
        if (!out.empty()) out += ", ";
        out += channel.name;
    }
    return out;
}

// CSS clips that paint a surface (background, border, radius, shadow, blur or
// text colour) get a visible preview surface on their motion wrapper so the
// animation is observable on real components; pure transform/opacity clips
// keep the transparent wrapper.
bool css_animates_surface(const anim::Clip& clip) {
    if (!clip.is_css()) return false;
    for (const anim::CssProperty property : clip.css->properties()) {
        switch (property) {
        case anim::CssProperty::BackgroundColor:
        case anim::CssProperty::BorderColor:
        case anim::CssProperty::BorderRadius:
        case anim::CssProperty::BoxShadow:
        case anim::CssProperty::Filter:
        case anim::CssProperty::BackdropFilter:
        case anim::CssProperty::Color:
        case anim::CssProperty::BackgroundImage:
        case anim::CssProperty::ClipPath:
        case anim::CssProperty::Width:
        case anim::CssProperty::Height:
        case anim::CssProperty::MinWidth:
        case anim::CssProperty::MinHeight:
        case anim::CssProperty::MaxWidth:
        case anim::CssProperty::MaxHeight:
        case anim::CssProperty::PaddingTop:
        case anim::CssProperty::PaddingRight:
        case anim::CssProperty::PaddingBottom:
        case anim::CssProperty::PaddingLeft:
        case anim::CssProperty::MarginTop:
        case anim::CssProperty::MarginRight:
        case anim::CssProperty::MarginBottom:
        case anim::CssProperty::MarginLeft:
        case anim::CssProperty::Top:
        case anim::CssProperty::Right:
        case anim::CssProperty::Bottom:
        case anim::CssProperty::Left:
        case anim::CssProperty::Gap:
        case anim::CssProperty::RowGap:
        case anim::CssProperty::ColumnGap:
        case anim::CssProperty::FlexBasis:
        case anim::CssProperty::FontSize:
            return true;
        default:
            break;
        }
    }
    return false;
}

Element label_plain(std::string_view value, float size, Color color) {
    Element el = text(std::string(value));
    el.text_size(size)
        .text_color(color)
        .text_selectable(false)
        .leading(1.2f)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    return el;
}

Element label_wrap(std::string_view value, float size, Color color, int lines,
                   float leading) {
    Element el = text(std::string(value));
    el.text_size(size)
        .text_color(color)
        .text_selectable(false)
        .leading(leading)
        .text_wrap(TextWrap::Wrap)
        .line_clamp(lines);
    return el;
}

Element caption(std::string_view value, float size, Color color,
                FontWeight weight = FontWeight::Regular) {
    Element el = label_plain(value, size, color);
    el.font_weight(weight);
    return el;
}

button::ButtonProps chrome_button_props(std::string_view value, float height,
                                        float font, float pad_x, bool active) {
    button::ButtonProps p;
    p.value = std::string(value);
    p.size = font;
    p.weight = "medium";
    p.compact = true;
    p.fit_content = true;
    p.height = height;
    p.padding_x = pad_x;
    p.radius = kRadiusSm;
    p.border = false;
    p.border_width = 0.0f;
    p.background = active ? kCText : kCTransparent;
    p.text_color = active ? kCBlack : kCMuted;
    p.hover = true;
    p.hover_background = active ? kCWhite : kCSurfaceRaised;
    p.hover_text_color = active ? kCBlack : kCText;
    return p;
}

button::ButtonProps action_button_props() {
    button::ButtonProps p;
    p.value = std::string(kReplay);
    p.size = kReplayFont;
    p.weight = "medium";
    p.compact = true;
    p.fit_content = true;
    p.height = kReplayHeight;
    p.padding_x = kReplayPadX;
    p.radius = kRadiusSm;
    p.border = true;
    p.border_width = kThinBorder;
    p.border_color = kCBorder;
    p.background = kCSurfaceRaised;
    p.text_color = kCText;
    p.hover = true;
    p.hover_background = kCSurfaceHigh;
    p.hover_border_color = kCBorderStrong;
    p.hover_text_color = kCWhite;
    return p;
}

std::string card_state_key(const anim::Clip& clip) {
    return std::string(kKeyStatePrefix) + clip.id;
}

std::string card_value_key(const anim::Clip& clip) {
    return std::string(kKeyValuePrefix) + clip.id;
}

std::string card_gen_key(const anim::Clip& clip) {
    return std::string(kKeyGenPrefix) + clip.id;
}

std::string card_demo_key(const anim::Clip& clip) {
    return std::string(kKeyDemoPrefix) + clip.id;
}

std::string card_nonce_key(const anim::Clip& clip) {
    return std::string(kKeyNoncePrefix) + clip.id;
}

std::string editor_name_for(const anim::Clip& clip) {
    return std::string(kEditorNamePrefix) + clip.id;
}

// Pending replay generations live in the view, not in app state: bumping one
// must invalidate old callbacks without dirtying the tree (a state write would
// force a full gallery rebuild for a paint-only replay).
std::map<std::string, int, std::less<>>& local_generations() {
    static std::map<std::string, int, std::less<>> gens;
    return gens;
}

int generation_value(const std::string& key) {
    const auto it = local_generations().find(key);
    return it == local_generations().end() ? 0 : it->second;
}

int bump_generation(Ui& ui, const std::string& key) {
    (void)ui;
    return ++local_generations()[key];
}

void set_autoplay(Ui& ui, bool on) {
    ui.state().set_bool(kKeyAuto, on);
    if (on) {
        g_applied_tick = -1;
        const int tick = ui.state().get_int(kKeyTick, 0) + 1;
        ui.state().set_int(kKeyTick, tick);
    }
    ui.request_repaint();
}

// ── Registry helpers ───────────────────────────────────────────────────────
void reset_root_animation(Element element) {
    if (!element.valid()) return;
    Node& n = detail::frame().node(element.id());
    n.motion_key.clear();
    n.motion_clip.clear();
    n.motion_alt_key.clear();
    n.motion_alt_clip.clear();
    n.motion_press_key.clear();
    n.motion_press_clip.clear();
    n.motion_click_key.clear();
    n.motion_click_clip.clear();
    n.motion_on_hover = false;
    n.motion_on_press = false;
    n.motion_on_click = false;
    n.motion_click_toggle = false;
    n.hover_clip.clear();
    n.style.anim_offset_x = 0.0f;
    n.style.anim_offset_y = 0.0f;
    n.style.anim_scale = 1.0f;
    n.style.opacity = 1.0f;
}

Element create_clean(Ui& ui, std::string_view component, const Props& props = {}) {
    Element el = ui.components().create(component, ui, props);
    reset_root_animation(el);
    return el;
}

void clear_click_handlers(NodeId id) {
    if (id == kInvalidNode) return;
    Node& n = detail::frame().node(id);
    n.on_click = nullptr;
    for (const NodeId child : n.children) clear_click_handlers(child);
}

bool node_alive(NodeId id) {
    return id != kInvalidNode && id < detail::frame().node_count();
}

struct InternalMotion {
    std::vector<std::pair<NodeId, std::string>> hover;
    std::vector<std::pair<NodeId, std::string>> press;
    std::vector<NodeId> hover_style;
};

void collect_internal_motion(NodeId id, InternalMotion& out) {
    if (!node_alive(id)) return;
    Node& n = detail::frame().node(id);
    if (n.motion_on_hover && !n.motion_key.empty()) {
        out.hover.emplace_back(id, n.motion_key);
    }
    if (n.motion_on_press && !n.motion_press_key.empty()) {
        out.press.emplace_back(id, n.motion_press_key);
    }
    if (n.has_hover_style && !n.hover_clip.empty()) {
        out.hover_style.push_back(id);
    }
    for (const NodeId child : n.children) collect_internal_motion(child, out);
}

menu::ContextMenuProps make_menu_props(float width) {
    menu::ContextMenuProps m;
    m.width = width;
    m.padding = kPreviewMenuPad;
    m.gap = kPreviewMenuGap;
    m.background = kCSurfaceRaised;
    m.border = true;
    m.border_width = kThinBorder;
    m.border_color = kCBorderStrong;
    m.radius = kRadiusMd;
    m.item_height = kPreviewMenuItemH;
    m.item_padding = 8.0f;
    m.item_radius = 5.0f;
    m.item_border = false;
    m.item_background = kCTransparent;
    m.item_hover_background = kCBorder;
    m.item_text_color = kCText;
    m.item_text_size = kPreviewMenuItemSize;
    m.item_weight = "regular";
    m.item_shortcut_size = kPreviewMenuItemShortcut;
    m.item_shortcut_color = kCDim;
    m.separator_height = kPreviewSeparatorH;
    m.separator_color = kCBorder;

    menu::MenuItem a;
    a.label = std::string(kMenuOptionA);
    m.items.push_back(a);

    menu::MenuItem b;
    b.label = std::string(kMenuOptionB);
    b.shortcut = std::string(kMenuShortcutB);
    m.items.push_back(b);

    menu::MenuItem sep;
    sep.separator = true;
    m.items.push_back(sep);

    menu::MenuItem c;
    c.label = std::string(kMenuOptionC);
    c.danger = true;
    m.items.push_back(c);
    return m;
}

select::SelectProps make_select_props(const std::string& name) {
    select::SelectProps sp;
    sp.name = name;
    sp.placeholder = std::string(kPreviewSelect);
    sp.width = kPreviewSelectWidth;
    sp.height = kPreviewSelectHeight;
    sp.radius = kRadiusMd;
    sp.border_width = kThinBorder;
    sp.border_color = kCBorderStrong;
    sp.background = kCSurfaceRaised;
    sp.text_color = kCText;
    sp.placeholder_color = kCDim;
    sp.text_size = kPreviewSelectText;
    sp.weight = "regular";
    sp.padding_x = 10.0f;
    sp.chevron = std::string(kChevronSvg);
    sp.chevron_size = 12.0f;
    sp.chevron_color = kCMuted;
    sp.chevron_padding = 10.0f;
    sp.menu_offset = 4.0f;
    sp.selected_background = kCSurfaceHigh;
    sp.menu = make_menu_props(kPreviewSelectWidth);
    return sp;
}

std::string make_asset_text(std::string_view path) {
    static std::map<std::string, std::string, std::less<>> texts;
    const std::string key(path);
    if (const auto it = texts.find(key); it != texts.end()) return it->second;
    std::ifstream stream(key, std::ios::binary);
    std::ostringstream out;
    if (stream) out << stream.rdbuf();
    texts[key] = out.str();
    return texts[key];
}

std::shared_ptr<dynamicimage::DynamicTexture> gallery_dynamic_texture() {
    static std::shared_ptr<dynamicimage::DynamicTexture> texture;
    if (texture) return texture;
    texture = std::make_shared<dynamicimage::DynamicTexture>();
    std::vector<uint8_t> pixels(
        size_t(kPreviewDriftFrames) * size_t(kPreviewDriftFrameH) * 4u);
    const Color from = rgb(palette::kSurfaceHigh);
    const Color to = rgb(palette::kTextDim);
    for (int y = 0; y < kPreviewDriftFrameH; ++y) {
        for (int x = 0; x < kPreviewDriftFrames; ++x) {
            const float fx = float(x) / float(kPreviewDriftFrames - 1);
            const float fy = float(y) / float(kPreviewDriftFrameH - 1);
            const float t = std::clamp(fx * 0.55f + fy * 0.45f, 0.0f, 1.0f);
            const Color c = mix(from, to, t);
            const size_t i = (size_t(y) * size_t(kPreviewDriftFrames) + size_t(x)) * 4u;
            pixels[i + 0] = c.r;
            pixels[i + 1] = c.g;
            pixels[i + 2] = c.b;
            pixels[i + 3] = 255;
        }
    }
    texture->update(pixels.data(), kPreviewDriftFrames, kPreviewDriftFrameH);
    return texture;
}

uint32_t sample_caret_a() {
    static const uint32_t value = uint32_t(kSampleCode.find("int sum"));
    return value;
}

uint32_t sample_caret_b() {
    static const uint32_t value = uint32_t(kSampleCode.find("return"));
    return value;
}

// ── Real component builder ─────────────────────────────────────────────────
struct RealComponent {
    Element component;
    bool hover_style_card = false;
};

RealComponent build_real_component(Ui& ui, const anim::Clip& clip,
                                   const std::string& trigger) {
    const Theme& th = ui.theme();
    const std::string scope = clip.scope;
    const std::string state_key = card_state_key(clip);
    const std::string value_key = card_value_key(clip);
    RealComponent out;

    if (scope == "global") {
        if (clip.role == "enter" || trigger == "enter") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewGlobalPanelW))
                    .set("height", double(kPreviewGlobalPanelH))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", 5.0)
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCBorderStrong)
                    .set("radius", double(kRadiusMd))
                    .set("scroll", false));
            for (int i = 0; i < 3; ++i) {
                panel.child(label_plain(
                    std::string(kEnterLabel) + " " + std::to_string(i + 1),
                    11.0f, th.fg_muted));
            }
            out.component = panel;
        } else if (clip.role == "transition" ||
                   (trigger == "hover" && !clip.paints_motion())) {
            button::ButtonProps bp;
            bp.value = std::string(kHoverLabel);
            bp.fit_content = true;
            bp.compact = true;
            bp.height = kPreviewHoverButtonH;
            bp.padding_x = kPreviewHoverButtonPad;
            bp.size = 11.5f;
            bp.weight = "medium";
            bp.radius = kRadiusMd;
            bp.border = true;
            bp.border_width = kThinBorder;
            bp.border_color = kCBorderStrong;
            bp.background = kCSurfaceRaised;
            bp.text_color = kCText;
            bp.hover_background = kCText;
            bp.hover_border_color = kCText;
            bp.hover_text_color = kCBlack;
            out.component = button::build(bp);
            out.hover_style_card = true;
        } else if (trigger == "loop" && clip.channel("offset_x") &&
                   clip.channel("offset_y")) {
            out.component = create_clean(
                ui, "shapes",
                Props{}.set("shape", "circle")
                    .set("width", double(kPreviewDriftDot))
                    .set("height", double(kPreviewDriftDot))
                    .set("fill", kCMuted)
                    .set("stroke", kCMuted)
                    .set("thickness", 0.0));
        } else if (trigger == "click" && clip.channel("offset_x")) {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewErrorW))
                    .set("height", double(kPreviewErrorH))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("justify", "center")
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCMuted)
                    .set("radius", double(kRadiusMd))
                    .set("scroll", false));
            panel.child(caption(kShakeLabel, 11.5f, th.fg, FontWeight::SemiBold));
            out.component = panel;
        } else if (trigger == "click") {
            button::ButtonProps bp;
            bp.value = std::string(kTapLabel);
            bp.fit_content = true;
            bp.compact = true;
            bp.height = kPreviewHoverButtonH;
            bp.padding_x = kPreviewHoverButtonPad;
            bp.size = 11.5f;
            bp.weight = "medium";
            bp.radius = kRadiusMd;
            bp.border = true;
            bp.border_width = kThinBorder;
            bp.border_color = kCBorderStrong;
            bp.background = kCSurfaceRaised;
            bp.text_color = kCText;
            bp.hover_background = kCSurfaceHigh;
            bp.hover_border_color = kCBorderStrong;
            bp.hover_text_color = kCWhite;
            out.component = button::build(bp);
        } else if (clip.role == "state") {
            Element row = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewThinkRowW))
                    .set("height", double(kPreviewThinkRowH))
                    .set("padding", 10.0)
                    .set("gap", 6.0)
                    .set("direction", "row")
                    .set("align", "center")
                    .set("justify", "center")
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCBorderStrong)
                    .set("radius", 18.0)
                    .set("scroll", false));
            for (int i = 0; i < 3; ++i) {
                row.child(create_clean(
                    ui, "shapes",
                    Props{}.set("shape", "circle")
                        .set("width", double(kPreviewThinkDot))
                        .set("height", double(kPreviewThinkDot))
                        .set("fill", kCMuted)
                        .set("stroke", kCMuted)
                        .set("thickness", 0.0)));
            }
            row.child(label_plain(kThinkingLabel, 11.0f, th.fg_muted));
            out.component = row;
        } else if (trigger == "loop") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewBreatheW))
                    .set("height", double(kPreviewBreatheH))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("align", "center")
                    .set("justify", "center")
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCBorderStrong)
                    .set("radius", double(kRadiusMd))
                    .set("scroll", false));
            panel.child(label_plain(kBreatheLabel, 11.5f, th.fg));
            out.component = panel;
        } else if (trigger == "hover") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewLiftW))
                    .set("height", double(kPreviewLiftH))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("align", "center")
                    .set("justify", "center")
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCBorderStrong)
                    .set("radius", double(kRadiusMd))
                    .set("scroll", false));
            panel.child(label_plain(kLiftLabel, 11.5f, th.fg));
            out.component = panel;
        } else {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("justify", "center")
                    .set("background", kCSurfaceRaised)
                    .set("border", true)
                    .set("border_width", double(kThinBorder))
                    .set("border_color", kCBorderStrong)
                    .set("radius", double(kRadiusMd))
                    .set("scroll", false));
            panel.child(label_plain(kContainerTitle, kPreviewTextSize, th.fg));
            out.component = panel;
        }
        return out;
    }

    if (scope == "base") {
        Element holder = div();
        holder.w(px(kPreviewBaseW)).h(px(kPreviewBaseH)).rounded(kRadiusMd)
            .border(kThinBorder, rgb(palette::kBorder)).clip()
            .bg(rgb(palette::kSurface));
        Element base = create_clean(
            ui, "base",
            Props{}.set("padding", double(kPreviewContainerPad))
                .set("gap", double(kPreviewContainerGap))
                .set("scroll", false));
        base.child(caption(kBaseTitle, 12.5f, th.fg, FontWeight::SemiBold));
        base.child(label_plain(kBaseBody, 10.5f, th.fg_muted));
        holder.child(base);
        out.component = holder;
    } else if (scope == "button") {
        button::ButtonProps bp;
        bp.value = std::string(kPreviewButton);
        bp.fit_content = true;
        bp.compact = true;
        bp.height = 28.0f;
        bp.padding_x = 12.0f;
        bp.size = 11.5f;
        bp.weight = "medium";
        bp.radius = kRadiusMd;
        bp.border = true;
        bp.border_width = kThinBorder;
        bp.border_color = kCBorderStrong;
        bp.background = kCSurfaceRaised;
        bp.text_color = kCText;
        bp.hover_background = kCSurfaceHigh;
        bp.hover_border_color = kCBorderStrong;
        bp.hover_text_color = kCWhite;
        out.component = button::build(bp);
    } else if (scope == "checkbox") {
        const bool checked = ui.state().get_bool(state_key, true);
        checkbox::CheckboxProps cp;
        cp.checked = checked;
        cp.size = kPreviewCheckboxSize;
        cp.radius = kPreviewCheckboxRadius;
        cp.border_width = 1.0f;
        cp.border_color = checked ? kCText : kCDim;
        cp.background = kCSurfaceRaised;
        cp.check_color = kCText;
        cp.on_change = [&ui, state_key](bool next) {
            ui.state().set_bool(state_key, next);
            ui.request_repaint();
        };
        out.component = checkbox::build(cp, ui);
    } else if (scope == "switch") {
        const bool checked = ui.state().get_bool(state_key, true);
        toggle::SwitchProps sp;
        sp.checked = checked;
        sp.width = kPreviewSwitchW;
        sp.height = kPreviewSwitchH;
        sp.track_color = kCSurfaceHigh;
        sp.track_on_color = kCText;
        sp.thumb_color = kCMuted;
        sp.thumb_on_color = kCBlack;
        sp.border_width = 0.0f;
        sp.on_change = [&ui, state_key](bool next) {
            ui.state().set_bool(state_key, next);
            ui.request_repaint();
        };
        out.component = toggle::build(sp, ui);
    } else if (scope == "slider") {
        slider::SliderProps sl;
        sl.value = double(ui.state().get_float(value_key, kSliderMid));
        sl.min = 0.0f;
        sl.max = 100.0f;
        sl.width = kPreviewSliderWidth;
        sl.height = kPreviewSliderHeight;
        sl.track_height = kPreviewSliderTrack;
        sl.thumb_size = kPreviewSliderThumb;
        sl.on_change = [&ui, value_key](float next) {
            ui.state().set_float(value_key, next);
            ui.request_repaint();
        };
        out.component = slider::build(sl, ui);
    } else if (scope == "input") {
        const std::string name = std::string(kInputNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "input",
            Props{}.set("name", name)
                .set("value", ui.state().get_string(name, ""))
                .set("placeholder", std::string(kInputPlaceholder))
                .set("size", 11.5)
                .set("width", double(kPreviewInputWidth))
                .set("height", double(kPreviewInputHeight))
                .set("padding_x", 10.0)
                .set("radius", double(kRadiusMd))
                .set("border", 1.0)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorderStrong)
                .set("background", kCSurfaceRaised)
                .set("text_color", kCText)
                .set("placeholder_color", kCDim));
    } else if (scope == "multilineinput") {
        const std::string name = std::string(kMultiNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "multilineinput",
            Props{}.set("name", name)
                .set("value", ui.state().get_string(name, ""))
                .set("placeholder", std::string(kPreviewMultiline))
                .set("size", 11.5)
                .set("width", double(kPreviewMultiWidth))
                .set("height", double(kPreviewMultiHeight))
                .set("min_height", 80.0)
                .set("padding_x", 10.0)
                .set("radius", double(kRadiusMd))
                .set("border", 1.0)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorderStrong)
                .set("background", kCSurfaceRaised)
                .set("text_color", kCText)
                .set("placeholder_color", kCDim));
    } else if (scope == "text") {
        Element txt = create_clean(
            ui, "text",
            Props{}.set("value", std::string(kPreviewTextLine))
                .set("size", double(kPreviewTextLineSize))
                .set("markdown", false)
                .set("selectable", false));
        txt.text_color(th.fg);
        out.component = txt;
    } else if (scope == "select") {
        const std::string name = std::string(kSelectNamePrefix) + clip.id;
        select::SelectProps sp = make_select_props(name);
        const std::string sel_value_key = std::string(kKeyValuePrefix) + sp.name;
        sp.value = ui.state().get_string(sel_value_key, "");
        sp.on_change = [&ui, sel_value_key](std::string picked) {
            ui.state().set_string(sel_value_key, picked);
            ui.request_repaint();
        };
        out.component = select::build(ui, sp);
    } else if (scope == "contextmenu") {
        out.component = menu::build(make_menu_props(kPreviewMenuWidth));
    } else if (scope == "overlay") {
        overlay::OverlayProps op;
        op.index = 0;
        op.visible = true;
        op.width = kPreviewOverlayW;
        op.height = kPreviewOverlayH;
        op.padding = kPreviewOverlayPad;
        op.gap = kPreviewOverlayGap;
        op.direction = "column";
        op.align = "start";
        op.justify = "center";
        op.background = kCSurfaceRaised;
        op.opacity = 1.0f;
        op.border = true;
        op.border_width = kThinBorder;
        op.border_color = kCBorderStrong;
        op.radius = kRadiusMd;
        op.state_key = std::string(kOverlayKeyPrefix) + clip.id;
        Element modal = overlay::build(op);
        modal.child(caption(kOverlayTitle, 12.0f, th.fg, FontWeight::SemiBold));
        button::ButtonProps accept;
        accept.value = std::string(kOverlayAction);
        accept.compact = true;
        accept.fit_content = true;
        accept.height = kReplayHeight;
        accept.padding_x = kReplayPadX;
        accept.size = 10.5f;
        accept.weight = "medium";
        accept.radius = kRadiusSm;
        accept.border = true;
        accept.border_width = kThinBorder;
        accept.border_color = kCBorderStrong;
        accept.background = kCSurfaceHigh;
        accept.text_color = kCText;
        accept.hover_background = kCBorder;
        accept.hover_border_color = kCBorderStrong;
        accept.hover_text_color = kCWhite;
        modal.child(button::build(accept));
        Element holder = div();
        holder.w(px(kPreviewOverlayW)).h(px(kPreviewOverlayH));
        holder.child(modal);
        out.component = holder;
    } else if (scope == "tooltip") {
        tooltip::TooltipProps tp;
        tp.value = std::string(kPreviewTooltip);
        tp.size = kPreviewTooltipSize;
        tp.padding_x = 10.0f;
        tp.padding_y = 5.0f;
        tp.background = kCSurfaceRaised;
        tp.text_color = kCText;
        tp.border = true;
        tp.border_width = kThinBorder;
        tp.border_color = kCBorderStrong;
        tp.radius = kRadiusSm;
        out.component = tooltip::build(tp);
    } else if (scope == "dragdrop") {
        Element zone = create_clean(
            ui, "dragdrop",
            Props{}.set("mode", "target")
                .set("key", std::string(kDragKeyPrefix) + clip.id)
                .set("group", "gallery")
                .set("accepts", "*")
                .set("width", double(kPreviewDragW))
                .set("height", double(kPreviewDragH))
                .set("padding", 12.0)
                .set("align", "center")
                .set("justify", "center")
                .set("background", kCSurfaceRaised)
                .set("border", true)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorderStrong)
                .set("radius", double(kRadiusMd)));
        zone.child(label_plain(kDragLabel, 11.0f, th.fg_muted));
        out.component = zone;
    } else if (scope == "code_editor") {
        const std::string name = editor_name_for(clip);
        Element editor = ui.components().create(
            "code_editor", ui,
            Props{}.set("name", name)
                .set("value", std::string(kSampleCode))
                .set("size", double(kPreviewEditorFont))
                .set("caret_animation", 1.0)
                .set("caret_line_animation", 1.0)
                .set("minimap", false)
                .set("auto_pair", false)
                .set("whitespace", "none")
                .set("scrollbar", "hidden")
                .set("radius", 0.0));
        reset_root_animation(editor);
        Element holder = div();
        holder.w(pct(100.0f)).h(px(kEditorPreviewHeight)).rounded(kRadiusSm)
            .border(kThinBorder, rgb(palette::kBorder)).clip()
            .bg(rgb(palette::kSurface));
        holder.child(editor);
        out.component = holder;
    } else if (scope == "resize") {
        const bool dots_handle = trigger == "hover" || trigger == "press";
        Element holder = div();
        holder.flex().items_center().justify_center()
            .w(px(kPreviewResizeW)).h(px(kPreviewResizeH))
            .rounded(kRadiusMd).border(kThinBorder, rgb(palette::kBorder)).clip()
            .bg(rgb(palette::kSurface));
        if (dots_handle) {
            holder.allow_overlap();
            Element rail = div();
            rail.absolute()
                .left((kPreviewResizeW - kPreviewResizeLineW) * 0.5f)
                .top((kPreviewResizeH - kPreviewResizeLineH) * 0.5f)
                .w(px(kPreviewResizeLineW)).h(px(kPreviewResizeLineH))
                .rounded(0.5f).bg(rgb(palette::kBorderStrong));
            holder.child(rail);
            holder.child(create_clean(
                ui, "resize",
                Props{}.set("axis", "horizontal")
                    .set("handle", "dots")
                    .set("thickness", double(kPreviewResizeThickness))
                    .set("radius", double(kRadiusSm))
                    .set("animated", true)
                    .set("key", std::string(kResizeKeyPrefix) + clip.id)));
        } else {
            holder.child(create_clean(
                ui, "resize",
                Props{}.set("axis", "horizontal")
                    .set("handle", "line")
                    .set("thickness", double(kPreviewResizeThickness))
                    .set("radius", double(kRadiusSm))
                    .set("animated", false)
                    .set("key", std::string(kResizeKeyPrefix) + clip.id)));
        }
        out.component = holder;
    } else if (scope == "scroll") {
        Element scroll = create_clean(
            ui, "scroll",
            Props{}.set("width", double(kPreviewScrollW))
                .set("height", double(kPreviewScrollH))
                .set("padding", double(kPreviewScrollPad))
                .set("gap", double(kPreviewScrollGap))
                .set("scroll", true)
                .set("scrollbar", "always")
                .set("scrollbar_x", "hidden")
                .set("scrollbar_width", 3.0)
                .set("scrollbar_hover_width", 5.0)
                .set("scrollbar_reserve", false)
                .set("scrollbar_reveal", "visible")
                .set("scrollbar_color", kCDim)
                .set("scrollbar_track_color", kCTransparent)
                .set("key", std::string(kScrollKeyPrefix) + clip.id));
        for (int i = 0; i < kPreviewScrollRows; ++i) {
            scroll.child(label_plain(std::string(kScrollRowPrefix) + std::to_string(i + 1),
                                     kPreviewScrollText, th.fg_muted));
        }
        out.component = scroll;
    } else if (scope == "terminal") {
        const std::string name = std::string(kTerminalNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "terminal",
            Props{}.set("name", name)
                .set("command", std::string(kTerminalCommand))
                .set("cols", double(kPreviewTerminalCols))
                .set("rows", double(kPreviewTerminalRows))
                .set("font_size", double(kPreviewTerminalFont))
                .set("padding", double(kPreviewTerminalPad)));
    } else if (scope == "effects") {
        Element fx = create_clean(
            ui, "effects",
            Props{}.set("kind", "border_beam")
                .set("border_width", 1.0)
                .set("glow", 6.0)
                .set("glow_strength", 0.35)
                .set("beam_from", kCText)
                .set("beam_to", kCSurfaceHigh)
                .set("beam_speed", 0.3)
                .set("beam_softness", 0.4)
                .set("beam_amount", 0.6));
        Element content = create_clean(
            ui, "containers",
            Props{}.set("width", double(kPreviewEffectW))
                .set("height", double(kPreviewEffectH))
                .set("padding", double(kPreviewContainerPad))
                .set("gap", double(kPreviewContainerGap))
                .set("align", "center")
                .set("justify", "center")
                .set("background", kCSurfaceRaised)
                .set("radius", double(kRadiusMd))
                .set("scroll", false));
        content.child(label_plain(kEffectsLabel, 11.5f, th.fg));
        fx.child(content);
        out.component = fx;
    } else if (scope == "containers") {
        Element panel = create_clean(
            ui, "containers",
            Props{}.set("width", double(kPreviewContainerWidth))
                .set("height", double(kPreviewContainerHeight))
                .set("padding", double(kPreviewContainerPad))
                .set("gap", double(kPreviewContainerGap))
                .set("justify", "center")
                .set("background", kCSurfaceRaised)
                .set("border", true)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorderStrong)
                .set("radius", double(kRadiusMd))
                .set("scroll", false));
        panel.child(caption(kContainerTitle, kPreviewTextSize, th.fg,
                            FontWeight::SemiBold));
        panel.child(label_plain(kContainerBody, 10.5f, th.fg_muted));
        out.component = panel;
    } else if (scope == "colorpicker") {
        out.component = create_clean(
            ui, "colorpicker",
            Props{}.set("width", double(kPreviewColorWidth))
                .set("value", std::string("#808080"))
                .set("compact", true)
                .set("show_alpha", false)
                .set("show_presets", false)
                .set("state_key", std::string(kColorNamePrefix) + clip.id));
    } else if (scope == "icon") {
        std::string svg = make_asset_text(kIconAsset);
        if (svg.empty()) svg = std::string(kFallbackIconSvg);
        out.component = create_clean(
            ui, "icon",
            Props{}.set("name", svg)
                .set("size", double(kPreviewIconSize))
                .set("color", kCText));
    } else if (scope == "shapes") {
        out.component = create_clean(
            ui, "shapes",
            Props{}.set("shape", "circle")
                .set("width", double(kPreviewShapeSize))
                .set("height", double(kPreviewShapeSize))
                .set("fill", kCText)
                .set("stroke", kCText)
                .set("thickness", 0.0));
    } else if (scope == "imagecontainer") {
        out.component = create_clean(
            ui, "imagecontainer",
            Props{}.set("src", std::string(kImageAsset))
                .set("width", double(kPreviewMediaW))
                .set("height", double(kPreviewMediaH))
                .set("fit", "cover")
                .set("radius", double(kRadiusSm))
                .set("border", true)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorder)
                .set("background", kCSurfaceRaised));
    } else if (scope == "gifviewer") {
        out.component = create_clean(
            ui, "gifviewer",
            Props{}.set("src", std::string(kGifAsset))
                .set("width", double(kPreviewMediaW))
                .set("height", double(kPreviewMediaH))
                .set("fit", "cover")
                .set("radius", double(kRadiusSm))
                .set("border", true)
                .set("border_width", double(kThinBorder))
                .set("border_color", kCBorder)
                .set("background", kCSurfaceRaised));
    } else if (scope == "dynamicimage") {
        dynamicimage::DynamicImageProps dp;
        dp.texture = gallery_dynamic_texture();
        dp.width = kPreviewDriftW;
        dp.height = kPreviewDriftH;
        dp.radius = kRadiusSm;
        dp.border = true;
        dp.border_width = kThinBorder;
        dp.border_color = kCBorder;
        dp.background = kCSurfaceRaised;
        out.component = dynamicimage::build(dp);
    } else if (scope == "markdown") {
        Element md = create_clean(
            ui, "markdown",
            Props{}.set("source", std::string(kMarkdownSource))
                .set("streaming", false)
                .set("selectable", false)
                .set("copy_button", false)
                .set("show_properties", false)
                .set("highlight", false)
                .set("size", 10.5)
                .set("line_height", 1.45));
        Element holder = div();
        holder.w(pct(100.0f)).px(4.0f);
        holder.child(md);
        out.component = holder;
    } else if (scope == "titlebar") {
        titlebar::TitlebarProps tp;
        tp.title.clear();
        tp.height = kPreviewTitlebarH;
        tp.show_minimize = true;
        tp.show_maximize = true;
        tp.show_close = true;
        tp.background = kCSurfaceRaised;
        tp.text_color = kCText;
        tp.render_left = [](Ui&) {
            Element t = text(std::string(kTitlebarText));
            t.text_size(11.5f).font_weight(FontWeight::Medium)
                .text_color(rgb(palette::kText)).text_selectable(false)
                .leading(1.2f).text_wrap(TextWrap::NoWrap).line_clamp(1)
                .px(10.0f).fit_width().shrink(0.0f);
            return t;
        };
        Element bar = titlebar::build(tp, ui);
        clear_click_handlers(bar.id());
        Element holder = div();
        holder.w(px(kPreviewTitlebarW)).h(px(kPreviewTitlebarH)).rounded(kRadiusSm)
            .border(kThinBorder, rgb(palette::kBorder)).clip()
            .bg(rgb(palette::kSurfaceRaised));
        holder.child(bar);
        out.component = holder;
    } else {
        out.component = create_clean(ui, scope, Props{});
    }
    return out;
}


Element wrap_mount(Ui& ui, const anim::Clip& clip, Element content, bool select_open) {
    (void)ui;
    Element mount = div();
    mount.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f)).p(kStagePad);
    if (clip.scope == "select" && select_open) {
        mount.items_start().pt(6.0f);
    }
    mount.child(content);
    return mount;
}

struct LoopGateEntry {
    NodeId node = kInvalidNode;
    std::string key;
    bool on = false;
    bool heavy = false;
};

struct LoopGateState {
    std::vector<LoopGateEntry> entries;
};

// Paint-only replay actions registered during a build and cycled by a timer
// without rebuilding the gallery. The weak owner invalidates old timers when
// a rebuild replaces the tree.
struct AutoPlayState {
    std::vector<std::function<void()>> actions;
};
std::weak_ptr<AutoPlayState> g_active_auto;

void schedule_auto_cycle(Ui& ui, const std::shared_ptr<AutoPlayState>& state) {
    ui.schedule_after(float(kAutoInterval), [&ui, state]() {
        if (g_active_auto.lock() != state) return;
        if (!ui.state().get_bool(kKeyAuto, false)) return;
        for (const auto& action : state->actions) {
            if (action) action();
        }
        schedule_auto_cycle(ui, state);
    });
}

// Data-driven classification: filters, backdrop filters and layout channels
// are the expensive CSS clips (texture captures / per-frame relayout).
bool clip_is_heavy(const anim::Clip& clip) {
    if (!clip.is_css() || !clip.css) return false;
    for (const anim::CssProperty property : clip.css->properties()) {
        if (anim::css_property_is_layout(property)) return true;
        if (property == anim::CssProperty::Filter ||
            property == anim::CssProperty::BackdropFilter) {
            return true;
        }
    }
    return false;
}

Element build_card(Ui& ui, const anim::Clip& clip, bool auto_fire,
                   const std::shared_ptr<LoopGateState>& gates,
                   const std::shared_ptr<AutoPlayState>& auto_state) {
    const Theme& th = ui.theme();
    const std::string scope = clip.scope;
    const std::string player_component = scope == "global" ? "gallery" : scope;
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;
    const bool live = ui.anim().live();
    const std::string state_key = card_state_key(clip);
    const std::string value_key = card_value_key(clip);
    const std::string gen_key = card_gen_key(clip);
    const std::string demo_key = card_demo_key(clip);
    const std::string nonce_key = card_nonce_key(clip);
    const std::string editor_name = editor_name_for(clip);
    const std::string select_open_key = std::string(kSelectNamePrefix) + clip.id + ".open";
    const bool is_state = trigger == "state";
    const bool state_bool_card = is_state && (scope == "checkbox" || scope == "switch");
    const bool state_slider_card = is_state && scope == "slider";
    const bool editor_state_card = scope == "code_editor" && is_state;
    const bool editor_loop_card = scope == "code_editor" && trigger == "loop";
    const bool select_enter_card = scope == "select" && trigger == "enter";
    const bool hover_style_card = trigger == "hover" && !clip.paints_motion();
    const bool exit_card = trigger == "exit";
    const bool timeline_card = clip.is_css() && clip.css &&
                               clip.css->spec.timeline.type != anim::TimelineType::Time;
    const bool loop_heavy = trigger == "loop" && clip_is_heavy(clip);
    const double hold_delay = double(clip.duration) + double(kReplayHold);
    bool auto_consumed = false;
    // Auto-play only fires paint-only replays: state cards, selects and
    // timelines still rebuild on their own trigger, never once per auto tick.
    const bool auto_rebuild = state_bool_card || state_slider_card || editor_state_card ||
                              editor_loop_card || select_enter_card || timeline_card || exit_card;
    const bool auto_actions = auto_fire && !auto_rebuild;

    if (auto_actions) {
        if (state_bool_card) {
            ui.state().set_bool(state_key, !ui.state().get_bool(state_key, true));
            auto_consumed = true;
        } else if (state_slider_card) {
            const float cur = ui.state().get_float(value_key, kSliderMid);
            ui.state().set_float(value_key, cur < kSliderMid ? kSliderHigh : kSliderLow);
            auto_consumed = true;
        } else if (editor_state_card) {
            const std::string caret_key = std::string(kKeyEditorCaretPrefix) + clip.id;
            const int next = 1 - ui.state().get_int(caret_key, 0);
            ui.state().set_int(caret_key, next);
            code_editor::reveal_offset(ui, editor_name,
                                       next ? sample_caret_b() : sample_caret_a());
            auto_consumed = true;
        } else if (editor_loop_card) {
            code_editor::reveal_offset(ui, editor_name, sample_caret_b());
            auto_consumed = true;
        } else if (select_enter_card) {
            const int gen = bump_generation(ui, gen_key);
            ui.state().set_bool(select_open_key, true);
            ui.schedule_after(float(hold_delay), [&ui, gen_key, gen, select_open_key]() {
                if (generation_value(gen_key) != gen) return;
                ui.state().set_bool(select_open_key, false);
                ui.request_repaint();
            });
            auto_consumed = true;
        }
    }

    RealComponent real = build_real_component(ui, clip, trigger);
    if (!real.component.valid()) real.component = div();

    InternalMotion internal;
    const bool internal_candidate =
        (trigger == "hover" || trigger == "press") &&
        (scope == "slider" || scope == "resize" || scope == "titlebar");
    if (internal_candidate) collect_internal_motion(real.component.id(), internal);
    const bool internal_hover =
        trigger == "hover" && (!internal.hover.empty() || !internal.hover_style.empty());
    const bool internal_press = trigger == "press" && !internal.press.empty();
    const bool internal_trigger = internal_hover || internal_press;

    if (hover_style_card) {
        // Paint-only hover blend: the node keeps its hover_clip and the core
        // advances hover_mix on due frames without rebuilding the gallery.
        real.component.hover_transition(clip.id);
        Node& node = detail::frame().node(real.component.id());
        node.hover_mix = 0.0f;
        node.hover_from = 0.0f;
        node.hover_to = 0.0f;
        node.hover_start = ui.anim().now();
    }

    const bool select_open = ui.state().get_bool(select_open_key, false);
    Element mount = wrap_mount(ui, clip, real.component, select_open);

    Element card = div();
    card.flex_col().w(pct(100.0f)).min_w(px(0.0f)).gap(kCardGap).p(kCardPad)
        .rounded(kCardRadius).bg(th.surface).border(kThinBorder, th.border);

    Element header = div();
    header.flex().items_center().justify_between().gap(8.0f).w(pct(100.0f))
        .h(px(kCardHeaderH)).shrink(0.0f);
    Element id_label = label_plain(clip.id, kCardIdSize, th.fg);
    id_label.font_weight(FontWeight::Medium).grow(1.0f).shrink(1.0f).min_w(px(0.0f)).ellipsis();
    header.child(id_label);
    header.child(label_plain(trigger_es(trigger), kCardTriggerSize, rgb(palette::kTextDim)));
    card.child(header);

    Element desc_box = div();
    desc_box.w(pct(100.0f)).h(px(kCardDescHeight)).shrink(0.0f);
    desc_box.child(label_wrap(clip.description, kCardDescSize, th.fg_muted,
                              kCardDescLines, kCardDescLeading));
    card.child(desc_box);

    Element stage = div();
    stage.flex().items_center().justify_center().w(pct(100.0f)).h(px(kCardStageH))
        .shrink(0.0f).rounded(kStageRadius).bg(rgb(palette::kSurfaceAlt))
        .border(kThinBorder, th.border).clip();

    std::function<void()> replay_action;

    if (hover_style_card) {
        stage.child(mount);
        const NodeId hover_id = real.component.id();
        const std::string hover_component = player_component;
        const std::string hover_clip_id = clip.id;
        replay_action = [&ui, hover_id, hover_component, hover_clip_id, hold_delay]() {
            const double now = ui.anim().now();
            Frame& fr = detail::frame();
            if (hover_id >= fr.node_count()) return;
            Node& n = fr.node(hover_id);
            if (n.hover_clip != hover_clip_id) return;
            n.hover_from = 0.0f;
            n.hover_to = 1.0f;
            n.hover_start = now;
            n.hover_mix = 0.0f;
            ui.anim().wake_now();
            ui.request_paint();
            ui.schedule_after(float(hold_delay), [&ui, hover_id, hover_component,
                                                  hover_clip_id]() {
                Frame& f2 = detail::frame();
                if (hover_id >= f2.node_count()) return;
                Node& n2 = f2.node(hover_id);
                if (n2.hover_clip != hover_clip_id || n2.component != hover_component)
                    return;
                n2.hover_from = 0.0f;
                n2.hover_to = 0.0f;
                n2.hover_mix = 0.0f;
                n2.hover_start = ui.anim().now();
                ui.request_paint();
            });
        };
        stage.cursor(Cursor::Hand);
        stage.on_click([action = replay_action]() { action(); });
    } else if (state_bool_card) {
        stage.child(mount);
        replay_action = [&ui, state_key]() {
            ui.state().set_bool(state_key, !ui.state().get_bool(state_key, true));
            ui.request_repaint();
        };
    } else if (state_slider_card) {
        stage.child(mount);
        replay_action = [&ui, value_key]() {
            const float cur = ui.state().get_float(value_key, kSliderMid);
            ui.state().set_float(value_key, cur < kSliderMid ? kSliderHigh : kSliderLow);
            ui.request_repaint();
        };
    } else if (editor_state_card) {
        stage.child(mount);
        const std::string caret_key = std::string(kKeyEditorCaretPrefix) + clip.id;
        replay_action = [&ui, caret_key, editor_name]() {
            const int next = 1 - ui.state().get_int(caret_key, 0);
            ui.state().set_int(caret_key, next);
            code_editor::reveal_offset(ui, editor_name,
                                       next ? sample_caret_b() : sample_caret_a());
            ui.request_repaint();
        };
    } else if (editor_loop_card) {
        stage.child(mount);
        replay_action = [&ui, editor_name]() {
            code_editor::reveal_offset(ui, editor_name, sample_caret_b());
            ui.request_repaint();
        };
    } else if (select_enter_card) {
        stage.child(mount);
        replay_action = [&ui, select_open_key, gen_key]() {
            bump_generation(ui, gen_key);
            ui.state().set_bool(select_open_key, !ui.state().get_bool(select_open_key, false));
            ui.request_repaint();
        };
    } else if (exit_card) {
        AnimStep exit_step{0.0f};
        std::string exit_key;
        if (live) {
            exit_step = ui.anim().hold(player_component, "exit:" + clip.id, clip.id);
            exit_key = exit_step.key();
        }
        const float u = std::clamp(exit_step.t(), 0.0f, 1.0f);
        Element inner = div();
        inner.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
        inner.opacity(clip.sample("opacity", u, 1.0f));
        inner.anim_scale(clip.sample("scale", u, 1.0f));
        inner.anim_offset(clip.sample("offset_x", u, 0.0f),
                          clip.sample("offset_y", u, 0.0f));
        inner.child(mount);
        stage.child(inner);
        if (!exit_key.empty()) {
            replay_action = [&ui, exit_key, gen_key, hold_delay]() {
                const int gen = bump_generation(ui, gen_key);
                ui.anim().snap(exit_key, 0.0f);
                ui.anim().set_target(exit_key, 1.0f);
                ui.request_repaint();
                ui.schedule_after(float(hold_delay), [&ui, gen_key, gen, exit_key]() {
                    if (generation_value(gen_key) != gen) return;
                    ui.anim().set_target(exit_key, 0.0f);
                    ui.request_repaint();
                });
            };
            stage.cursor(Cursor::Hand);
            stage.on_click([action = replay_action]() { action(); });
        }
    } else if (internal_trigger) {
        stage.child(mount);
        const InternalMotion captured = internal;
        const std::string clip_id = clip.id;
        replay_action = [&ui, captured, gen_key, hold_delay, clip_id]() {
            std::vector<std::string> keys;
            std::vector<NodeId> style_ids;
            for (const NodeId id : captured.hover_style) {
                if (!node_alive(id)) continue;
                Node& n = detail::frame().node(id);
                if (!n.has_hover_style || n.hover_clip != clip_id) continue;
                n.hover_from = 0.0f;
                n.hover_to = 1.0f;
                n.hover_start = ui.anim().now();
                n.hover_mix = 0.0f;
                style_ids.push_back(id);
            }
            for (const auto& entry : captured.hover) {
                const NodeId id = entry.first;
                const std::string& key = entry.second;
                if (!node_alive(id)) continue;
                Node& n = detail::frame().node(id);
                if (n.motion_key != key) continue;
                n.motion_on_hover = false;
                keys.push_back(key);
            }
            for (const auto& entry : captured.press) {
                const NodeId id = entry.first;
                const std::string& key = entry.second;
                if (!node_alive(id)) continue;
                Node& n = detail::frame().node(id);
                if (n.motion_press_key != key) continue;
                n.motion_on_press = false;
                keys.push_back(key);
            }
            for (const std::string& key : keys) {
                ui.anim().snap(key, 0.0f);
                ui.anim().set_target(key, 1.0f);
            }
            ui.request_paint();
            const int gen = bump_generation(ui, gen_key);
            ui.schedule_after(float(hold_delay),
                              [&ui, gen_key, gen, keys, style_ids, clip_id]() {
                if (generation_value(gen_key) != gen) return;
                for (const NodeId id : style_ids) {
                    if (!node_alive(id)) continue;
                    Node& n = detail::frame().node(id);
                    if (!n.has_hover_style || n.hover_clip != clip_id) continue;
                    n.hover_from = n.hover_mix;
                    n.hover_to = 0.0f;
                    n.hover_start = ui.anim().now();
                }
                for (const std::string& key : keys) ui.anim().set_target(key, 0.0f);
                ui.request_paint();
            });
        };
    } else if (timeline_card) {
        const std::string scroll_key = std::string(kScrollKeyPrefix) + "css." + clip.id;
        Element viewport = div();
        viewport.w(pct(100.0f)).h(pct(100.0f)).clip();
        ScrollOptions so;
        so.enabled = true;
        so.mode = ScrollbarMode::Hidden;
        so.axis = ScrollAxis::Vertical;
        so.reserve_space = false;
        viewport.scroll_options(so).scroll_key(scroll_key);
        Element track = div();
        track.flex_col().items_center().w(pct(100.0f)).gap(kStagePad);
        track.child(div().w(pct(100.0f)).h(px(44.0f)).shrink(0.0f));
        Element trigger_layer = div();
        trigger_layer.flex().items_center().justify_center().w(pct(100.0f)).h(px(96.0f))
            .p(kStagePad).rounded(kStageRadius).bg(rgb(palette::kSurfaceHigh))
            .border(kThinBorder, rgb(palette::kBorderStrong));
        trigger_layer.child(mount);
        if (live) {
            const AnimStep step = ui.anim().motion(
                player_component, "gallery:" + clip.id + ":timeline", clip.id, true);
            trigger_layer.motion(step);
            if (gates && !step.key().empty()) {
                gates->entries.push_back(
                    LoopGateEntry{trigger_layer.id(), std::string(step.key()), false, clip_is_heavy(clip)});
                ui.anim().set_target(step.key(), 0.0f);
            }
        }
        track.child(trigger_layer);
        track.child(div().w(pct(100.0f)).h(px(220.0f)).shrink(0.0f));
        viewport.child(track);
        const NodeId vp_id = viewport.id();
        viewport.on_layout([vp_id](Rect) {
            Frame& fr = detail::frame();
            if (vp_id >= fr.node_count()) return;
            Node& vn = fr.node(vp_id);
            if (vn.scroll_offset <= 0.01f && vn.scroll_max > 1.0f) {
                layout::set_scroll_offset(fr, vp_id, vn.scroll_max * 0.45f, 0.0f);
            }
        });
        stage.child(viewport);
        replay_action = [&ui]() { ui.request_repaint(); };
    } else {
        Element trigger_layer = div();
        trigger_layer.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
        if (css_animates_surface(clip)) {
            trigger_layer.p(kStagePad).rounded(kStageRadius).bg(rgb(palette::kSurfaceHigh))
                .border(kThinBorder, rgb(palette::kBorderStrong));
        }
        trigger_layer.child(mount);
        std::string trigger_key;
        if (live) {
            const std::string role = "gallery:" + clip.id;
            if (trigger == "hover" && clip.paints_motion()) {
                trigger_key = anim::motion_hover(ui, trigger_layer, player_component,
                                                 role + ":hover", clip.id).key();
            } else if (trigger == "press") {
                trigger_key = anim::motion_press(ui, trigger_layer, player_component,
                                                 role + ":press", clip.id).key();
            } else if (trigger == "click") {
                trigger_key = anim::motion_click(ui, trigger_layer, player_component,
                                                 role + ":click", clip.id, false).key();
            } else if (trigger == "toggle") {
                trigger_key = anim::motion_click(ui, trigger_layer, player_component,
                                                 role + ":toggle", clip.id, true).key();
            } else if (trigger == "loop") {
                const int nonce = ui.state().get_int(nonce_key, 0);
                trigger_key = anim::motion_loop(
                    ui, trigger_layer, player_component,
                    role + ":loop:" + std::to_string(nonce), clip.id).key();
                if (!trigger_key.empty()) {
                    if (loop_heavy) {
                        // Expensive loops (filters, backdrop-filter, layout
                        // relayout) stay idle until hovered or played on demand;
                        // their clips also declare paint_hz=30.
                        ui.anim().set_target(trigger_key, 0.0f);
                        trigger_layer.on_hover_enter([&ui, trigger_key]() {
                            ui.anim().set_target(trigger_key, 1.0f);
                            ui.request_paint();
                        });
                        trigger_layer.on_hover_leave([&ui, trigger_key]() {
                            ui.anim().set_target(trigger_key, 0.0f);
                            ui.request_paint();
                        });
                    } else if (gates) {
                        gates->entries.push_back(
                            LoopGateEntry{trigger_layer.id(), trigger_key, false, false});
                        ui.anim().set_target(trigger_key, 0.0f);
                    }
                }
            } else if (trigger == "enter") {
                trigger_key = anim::motion_enter(ui, trigger_layer, player_component,
                                                 role + ":enter", clip.id).key();
            }
        }
        if (trigger == "hover" || trigger == "press") {
            Element replay_layer = div();
            replay_layer.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
            replay_layer.child(trigger_layer);
            std::string replay_key;
            if (live) {
                const AnimStep rs = ui.anim().motion(
                    player_component, "gallery:" + clip.id + ":replay", clip.id);
                replay_key = rs.key();
                replay_layer.motion(rs);
            }
            if (!replay_key.empty()) {
                replay_action = [&ui, replay_key, gen_key, hold_delay]() {
                    const int gen = bump_generation(ui, gen_key);
                    ui.anim().snap(replay_key, 0.0f);
                    ui.anim().set_target(replay_key, 1.0f);
                    ui.request_paint();
                    ui.schedule_after(float(hold_delay),
                                      [&ui, gen_key, gen, replay_key]() {
                        if (generation_value(gen_key) != gen) return;
                        ui.anim().set_target(replay_key, 0.0f);
                        ui.request_paint();
                    });
                };
            }
            stage.child(replay_layer);
        } else {
            stage.child(trigger_layer);
            if (!trigger_key.empty()) {
                if (trigger == "loop") {
                    if (loop_heavy) {
                        // Heavy loops replay one bounded pass and switch off
                        // by themselves instead of running until the next tab.
                        const float span = float(clip.duration) + 0.05f;
                        replay_action = [&ui, trigger_key, span]() {
                            ui.anim().snap(trigger_key, 0.0f);
                            ui.anim().set_target(trigger_key, 1.0f);
                            ui.request_paint();
                            ui.schedule_after(span, [&ui, trigger_key]() {
                                ui.anim().set_target(trigger_key, 0.0f);
                                ui.request_paint();
                            });
                        };
                    } else {
                        // Light loops are gated by visibility; replaying is a
                        // paint-only restart, never a tree rebuild.
                        replay_action = [&ui, trigger_key]() {
                            ui.anim().restart(trigger_key);
                            ui.request_paint();
                        };
                    }
                } else if (trigger == "toggle") {
                    replay_action = [&ui, trigger_key]() {
                        ui.anim().toggle_target(trigger_key);
                        ui.request_paint();
                    };
                } else if (trigger == "enter" || trigger == "click") {
                    replay_action = [&ui, trigger_key]() {
                        ui.anim().snap(trigger_key, 0.0f);
                        ui.anim().set_target(trigger_key, 1.0f);
                        ui.request_paint();
                    };
                }
            }
        }
    }

    if (auto_actions && !auto_consumed && replay_action && trigger != "loop") {
        replay_action();
    }
    if (replay_action && trigger != "loop" && !auto_rebuild &&
        ui.state().get_bool(kKeyAuto, false)) {
        auto_state->actions.push_back(replay_action);
    }

    card.child(stage);

    Element insp = label_plain(
        std::string(kInspirationPrefix) + inspiration_label(clip.inspiration),
        kCardInspSize, rgb(palette::kTextDim));
    insp.h(px(kCardInspH)).shrink(0.0f).w(pct(100.0f)).ellipsis();
    card.child(insp);

    Element footer = div();
    footer.flex().items_center().justify_between().gap(8.0f).w(pct(100.0f))
        .h(px(kCardFooterH)).shrink(0.0f);
    const int ms = int(std::lround(double(clip.duration) * double(kMsPerSecond)));
    std::string meta = std::string(trigger_es(trigger)) + " · " +
                       std::to_string(ms) + " ms";
    const std::string channels = channels_text(clip);
    if (!channels.empty()) meta += " · " + channels;
    Element meta_el = label_plain(meta, kCardMetaSize, rgb(palette::kTextDim));
    meta_el.grow(1.0f).shrink(1.0f).min_w(px(0.0f)).ellipsis();
    footer.child(meta_el);
    Element replay_btn = button::build(action_button_props());
    if (replay_action) {
        replay_btn.on_click([action = replay_action]() { action(); });
    }
    footer.child(replay_btn);
    card.child(footer);

    return card;
}

Element build_real_components(Ui& ui) {
    const Theme& th = ui.theme();
    Element panel = div();
    panel.flex_col().w(pct(100.0f)).gap(kPanelGap).p(kPanelPad)
        .rounded(kCardRadius).bg(th.surface).border(kThinBorder, th.border);

    Element head = div();
    head.flex().items_center().justify_between().gap(8.0f).w(pct(100.0f));
    head.child(caption(kRealTitle, kPanelHeaderSize, th.fg, FontWeight::Medium));
    head.child(label_plain(kRealHint, kPanelHintSize, rgb(palette::kTextDim)));
    panel.child(head);

    Element content = div();
    content.flex().items_center().gap(kPanelColumnGap).w(pct(100.0f));

    Element controls_col = div();
    controls_col.flex_col().gap(4.0f).grow(1.0f).min_w(px(0.0f));
    Element controls_row = div();
    controls_row.flex().items_start().justify_between().gap(kPanelControlGap).w(pct(100.0f));

    auto cell = [&](std::string_view name, Element control) {
        Element c = div();
        c.flex_col().items_start().gap(4.0f).shrink(0.0f);
        Element slot = div();
        slot.flex().items_center().h(px(kPanelControlH));
        slot.child(control);
        c.child(slot);
        c.child(label_plain(name, kPanelCaptionSize, rgb(palette::kTextDim)));
        return c;
    };

    Element real_button = ui.components().create(
        "button", ui,
        Props{}.set("value", std::string(kRealButton))
            .set("size", 11.5)
            .set("weight", "medium")
            .set("compact", true)
            .set("fit_content", true)
            .set("height", 28.0)
            .set("padding_x", 10.0)
            .set("radius", double(kRadiusMd))
            .set("border", true)
            .set("border_width", double(kThinBorder))
            .set("border_color", kCBorderStrong)
            .set("background", kCSurfaceRaised)
            .set("text_color", kCText)
            .set("hover_background", kCSurfaceHigh)
            .set("hover_border_color", kCBorderStrong)
            .set("hover_text_color", kCWhite));
    controls_row.child(cell("button", real_button));

    const bool checked = ui.state().get_bool(kKeyCheckbox, false);
    Element cb = ui.components().create(
        "checkbox", ui,
        Props{}.set("checked", checked)
            .set("size", 20.0)
            .set("radius", 5.0)
            .set("border_width", 1.0)
            .set("border_color", checked ? kCText : kCDim)
            .set("background", kCSurfaceRaised)
            .set("check_color", kCText));
    cb.on_click([&ui]() {
        ui.state().set_bool(kKeyCheckbox, !ui.state().get_bool(kKeyCheckbox, false));
        ui.request_repaint();
    });
    controls_row.child(cell("checkbox", cb));

    const bool switch_on = ui.state().get_bool(kKeySwitch, true);
    Element sw = ui.components().create(
        "switch", ui,
        Props{}.set("checked", switch_on)
            .set("width", double(kPreviewSwitchW))
            .set("height", double(kPreviewSwitchH))
            .set("track_color", kCSurfaceHigh)
            .set("track_on_color", kCText)
            .set("thumb_color", kCMuted)
            .set("thumb_on_color", kCBlack)
            .set("border_width", 0.0));
    sw.on_click([&ui]() {
        ui.state().set_bool(kKeySwitch, !ui.state().get_bool(kKeySwitch, true));
        ui.request_repaint();
    });
    controls_row.child(cell("switch", sw));

    const double slider_value = double(ui.state().get_float(kKeySlider, kSliderMid));
    Element slider = ui.components().create(
        "slider", ui,
        Props{}.set("value", slider_value)
            .set("min", 0.0)
            .set("max", 100.0)
            .set("width", double(kPanelSliderWidth))
            .set("height", double(kPreviewSliderHeight))
            .set("track_height", double(kPreviewSliderTrack))
            .set("thumb_size", double(kPreviewSliderThumb)));
    slider.on_drag([&ui](float normalized) {
        ui.state().set_float(kKeySlider, std::clamp(normalized, 0.0f, 1.0f) * 100.0f);
        ui.request_repaint();
    });
    controls_row.child(cell("slider", slider));

    Element input = ui.components().create(
        "input", ui,
        Props{}.set("name", std::string(kKeyInput))
            .set("value", ui.state().get_string(kKeyInput, ""))
            .set("placeholder", std::string(kInputPlaceholder))
            .set("size", 11.5)
            .set("width", double(kPanelInputWidth))
            .set("height", 30.0)
            .set("padding_x", 10.0)
            .set("radius", double(kRadiusMd))
            .set("border", 1.0)
            .set("border_width", double(kThinBorder))
            .set("border_color", kCBorderStrong)
            .set("background", kCSurfaceRaised)
            .set("text_color", kCText)
            .set("placeholder_color", kCDim));
    controls_row.child(cell("input", input));

    controls_col.child(controls_row);
    content.child(controls_col);

    Element editor_col = div();
    editor_col.flex_col().gap(4.0f).w(px(kPanelEditorWidth)).shrink(0.0f);
    Element editor_holder = div();
    editor_holder.w(pct(100.0f)).h(px(kPanelEditorHeight)).rounded(kRadiusSm)
        .border(kThinBorder, rgb(palette::kBorder)).clip()
        .bg(rgb(palette::kSurface));
    Element editor = ui.components().create(
        "code_editor", ui,
        Props{}.set("name", std::string(kKeyEditor))
            .set("value", std::string(kSampleCode))
            .set("size", 10.5)
            .set("caret_animation", 1.0)
            .set("caret_line_animation", 1.0)
            .set("minimap", false)
            .set("auto_pair", false)
            .set("whitespace", "none")
            .set("scrollbar", "hidden")
            .set("radius", 0.0));
    reset_root_animation(editor);
    editor_holder.child(editor);
    editor_col.child(editor_holder);
    editor_col.child(label_plain(kRealEditorCaption, kPanelCaptionSize,
                                 rgb(palette::kTextDim)));
    content.child(editor_col);
    panel.child(content);
    return panel;
}

} // namespace

Element build(Ui& ui) {
    const Theme& th = ui.theme();
    const std::vector<const anim::Clip*> clips = ui.anim().clips();

    const bool autoplay = ui.state().get_bool(kKeyAuto, false);
    const int tick = ui.state().get_int(kKeyTick, 0);
    const bool auto_fire = autoplay && tick > 0 && tick != g_applied_tick;
    if (auto_fire) g_applied_tick = tick;

    Element root = create_clean(
        ui, "base",
        Props{}.set("padding", double(kPagePad))
            .set("gap", double(kPageGap))
            .set("scrollbar_width", 4.0)
            .set("scrollbar_hover_width", 6.0)
            .set("scrollbar_color", kCDim)
            .set("scrollbar_track_color", kCTransparent));

    std::set<std::string, std::less<>> scope_set;
    for (const anim::Clip* clip : clips) scope_set.insert(clip->scope);

    Element header = div();
    header.flex().items_center().justify_between().gap(12.0f).w(pct(100.0f)).shrink(0.0f);
    Element title_col = div();
    title_col.flex_col().gap(2.0f).min_w(px(0.0f));
    Element title = text(std::string(kTitle));
    title.text_size(kTitleSize).font_weight(FontWeight::Medium).text_color(th.fg)
        .text_selectable(false).leading(1.15f).text_wrap(TextWrap::NoWrap).line_clamp(1);
    title_col.child(title);
    const std::string subtitle =
        std::to_string(clips.size()) + " clips · " + std::to_string(scope_set.size()) +
        " ámbitos · animations/*.json · «Reproducir» o pasá el cursor";
    title_col.child(label_plain(subtitle, kSubtitleSize, rgb(palette::kTextDim)));
    Element auto_cell = div();
    auto_cell.flex().items_center().gap(8.0f).shrink(0.0f);
    auto_cell.child(label_plain(kAutoLabel, 11.0f, autoplay ? th.fg : th.fg_muted));

    toggle::SwitchProps auto_sw;
    auto_sw.checked = autoplay;
    auto_sw.width = 36.0f;
    auto_sw.height = 20.0f;
    auto_sw.track_color = kCSurfaceHigh;
    auto_sw.track_on_color = kCText;
    auto_sw.thumb_color = kCMuted;
    auto_sw.thumb_on_color = kCBlack;
    auto_sw.border_width = 0.0f;
    auto_sw.on_change = [&ui](bool next) { set_autoplay(ui, next); };
    auto_cell.child(toggle::build(auto_sw, ui));
    header.child(title_col);
    header.child(auto_cell);
    root.child(header);

    std::string filter = ui.state().get_string(kKeyFilter, std::string(kAllScopes));
    const float tab_offset = ui.scroll_offset_x(kKeyTabs);
    Element tabs_bar = div();
    tabs_bar.flex().items_center().gap(6.0f).w(pct(100.0f)).h(px(kTabStripHeight))
        .shrink(0.0f);
    auto arrow_button = [&](std::string_view svg, float dir, bool enabled) {
        Element btn = div();
        btn.flex().items_center().justify_center().w(px(kTabArrowSize))
            .h(px(kTabArrowSize)).shrink(0.0f).rounded(kRadiusSm)
            .opacity(enabled ? 1.0f : 0.3f);
        if (enabled) {
            btn.cursor(Cursor::Hand);
            Style hover = btn.style();
            hover.bg = rgb(palette::kSurfaceRaised);
            btn.hover_style(hover);
        }
        Element icon = div();
        icon.w(px(kTabArrowIcon)).h(px(kTabArrowIcon)).shrink(0.0f);
        icon.icon_svg(std::string(svg));
        icon.icon_tint(rgb(palette::kTextMuted));
        btn.child(icon);
        if (enabled) {
            btn.on_click([&ui, dir]() {
                const float cur = ui.scroll_offset_x(kKeyTabs);
                const float next = std::max(0.0f, cur + dir * kTabScrollStep);
                ui.set_scroll_offset_x(kKeyTabs, next);
                ui.request_repaint();
            });
        }
        return btn;
    };
    Element tab_scroll = div();
    tab_scroll.flex_col().grow(1.0f).min_w(px(0.0f)).h(px(kTabStripHeight)).shrink(1.0f);
    ScrollOptions tab_opts;
    tab_opts.enabled = true;
    tab_opts.mode = ScrollbarMode::Auto;
    tab_opts.axis = ScrollAxis::Horizontal;
    tab_opts.width = kTabsScrollbar;
    tab_opts.hover_width = kTabsScrollbar + 2.0f;
    tab_opts.inset = 1.0f;
    tab_opts.min_thumb = 28.0f;
    tab_opts.reserve_space = false;
    tab_opts.thumb_color = rgb(palette::kTextDim);
    tab_opts.track_color = colors::transparent;
    tab_scroll.scroll_options(tab_opts);
    tab_scroll.scroll_key(kKeyTabs);
    Element tab_row = div();
    tab_row.flex().items_center().gap(kTabGap).h(px(kTabHeight)).fit_width();
    auto add_tab = [&](std::string_view name, bool active) {
        Element tab = button::build(chrome_button_props(name, kTabHeight, kTabFont,
                                                        kTabPadX, active));
        const std::string value(name);
        tab.on_click([&ui, value]() {
            ui.state().set_string(kKeyFilter, value);
            ui.request_repaint();
        });
        tab_row.child(tab);
    };
    add_tab(kAllScopes, filter == kAllScopes);
    for (const std::string& scope : scope_set) add_tab(scope, filter == scope);
    tab_scroll.child(tab_row);
    tabs_bar.child(arrow_button(kChevronLeftSvg, -1.0f, tab_offset > 0.5f));
    tabs_bar.child(tab_scroll);
    tabs_bar.child(arrow_button(kChevronRightSvg, 1.0f, true));
    root.child(tabs_bar);

    root.child(build_real_components(ui));

    auto gates = std::make_shared<LoopGateState>();
    auto auto_state = std::make_shared<AutoPlayState>();
    Element grid = div();
    grid.grid().grid_cols(kGridCols).gap(kGridGap).w(pct(100.0f));
    for (const anim::Clip* clip : clips) {
        if (filter != kAllScopes && clip->scope != filter) continue;
        grid.child(build_card(ui, *clip, auto_fire, gates, auto_state));
    }
    root.child(grid);
    if (autoplay && !auto_state->actions.empty()) {
        g_active_auto = auto_state;
        schedule_auto_cycle(ui, auto_state);
    } else if (!autoplay) {
        g_active_auto.reset();
    }
    // Visibility-aware loop activation: cards entering the viewport start
    // their loop; cards leaving it stop and stop waking the host. Light loops
    // use a small pre-roll margin, expensive ones start only when visible.
    if (ui.anim().live() && !gates->entries.empty()) {
        auto update = [&ui, gates]() {
            const Frame& fr = detail::frame();
            for (LoopGateEntry& entry : gates->entries) {
                if (entry.key.empty() || entry.node == kInvalidNode ||
                    entry.node >= fr.node_count()) {
                    continue;
                }
                const float margin = entry.heavy ? 0.0f : kLoopVisibleMargin;
                const bool visible = paint::node_paint_visible(fr, entry.node, margin);
                if (visible == entry.on) continue;
                entry.on = visible;
                ui.anim().set_target(entry.key, visible ? 1.0f : 0.0f);
                if (visible) ui.request_paint();
            }
        };
        root.on_layout([update](Rect) { update(); });
        root.on_scroll([update](float, float, float, float) { update(); });
    }
    return root;
}

} // namespace anim_gallery
