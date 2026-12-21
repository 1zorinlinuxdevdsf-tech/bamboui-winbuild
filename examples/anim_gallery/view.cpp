#include "view.hpp"

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <bamboo/core/frame.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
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
constexpr float kStagePad = 8.0f;
constexpr float kStagePadSmall = 6.0f;
constexpr float kStageRadius = 8.0f;
constexpr float kThinBorder = 1.0f;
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

// Stage heights per real component so each real instance fits its natural box.
constexpr float kStageHCompact = 78.0f;
constexpr float kStageHInput = 88.0f;
constexpr float kStageHMulti = 122.0f;
constexpr float kStageHBase = 104.0f;
constexpr float kStageHContainers = 100.0f;
constexpr float kStageHMenu = 128.0f;
constexpr float kStageHSelect = 140.0f;
constexpr float kStageHOverlay = 118.0f;
constexpr float kStageHTooltip = 70.0f;
constexpr float kStageHCode = 148.0f;
constexpr float kStageHTerminal = 112.0f;
constexpr float kStageHEffects = 108.0f;
constexpr float kStageHText = 66.0f;
constexpr float kStageHMarkdown = 160.0f;
constexpr float kStageHColor = 326.0f;
constexpr float kStageHScroll = 112.0f;
constexpr float kStageHMedia = 112.0f;
constexpr float kStageHTitlebar = 74.0f;
constexpr float kStageHResize = 106.0f;
constexpr float kStageHGlobal = 104.0f;

// Real component props (logical px / real content).
constexpr float kPreviewInputWidth = 250.0f;
constexpr float kPreviewInputHeight = 38.0f;
constexpr float kPreviewMultiWidth = 254.0f;
constexpr float kPreviewMultiHeight = 78.0f;
constexpr float kPreviewCheckboxSize = 22.0f;
constexpr float kPreviewSliderWidth = 220.0f;
constexpr float kPreviewSliderHeight = 28.0f;
constexpr float kPreviewContainerWidth = 250.0f;
constexpr float kPreviewContainerHeight = 68.0f;
constexpr float kPreviewContainerPad = 10.0f;
constexpr float kPreviewContainerGap = 6.0f;
constexpr float kPreviewMenuWidth = 196.0f;
constexpr float kPreviewMenuItemH = 28.0f;
constexpr float kPreviewMenuItemSize = 12.0f;
constexpr float kPreviewSelectWidth = 224.0f;
constexpr float kPreviewSelectHeight = 36.0f;
constexpr float kPreviewSelectText = 13.0f;
constexpr float kPreviewOverlayW = 260.0f;
constexpr float kPreviewOverlayH = 86.0f;
constexpr float kPreviewOverlayPad = 12.0f;
constexpr float kPreviewOverlayGap = 6.0f;
constexpr float kPreviewTooltipSize = 12.0f;
constexpr float kPreviewTextSize = 14.0f;
constexpr float kPreviewIconSize = 36.0f;
constexpr float kPreviewShapeSize = 46.0f;
constexpr float kPreviewMediaW = 250.0f;
constexpr float kPreviewMediaH = 92.0f;
constexpr float kPreviewScrollW = 260.0f;
constexpr float kPreviewScrollH = 78.0f;
constexpr float kPreviewScrollPad = 8.0f;
constexpr float kPreviewScrollGap = 6.0f;
constexpr int kPreviewScrollRows = 8;
constexpr float kPreviewScrollText = 12.0f;
constexpr float kPreviewTitlebarH = 34.0f;
constexpr float kPreviewResizeLineThickness = 22.0f;
constexpr float kPreviewEditorFont = 11.0f;
constexpr float kPreviewTerminalFont = 11.0f;
constexpr int kPreviewTerminalCols = 34;
constexpr int kPreviewTerminalRows = 5;
constexpr float kPreviewTerminalPad = 8.0f;
constexpr float kPreviewColorWidth = 240.0f;
constexpr float kPreviewDriftW = 380.0f;
constexpr float kPreviewDriftH = 190.0f;
constexpr float kPreviewDriftShape = 52.0f;
constexpr float kPreviewThinkDot = 10.0f;
constexpr float kPreviewGlobalPad = 10.0f;
constexpr int kPreviewDriftFrames = 160;
constexpr int kPreviewDriftFrameH = 90;
constexpr uint32_t kCaretOffsetAInt = 2u;
constexpr uint32_t kCaretOffsetBInt = 42u;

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
    "Cada tarjeta instancia el componente real de su ámbito y le aplica su clip de "
    "animations/<scope>/: pasá el cursor, pulsá, hacé click, escribí o usá «Reproducir».";

// Real component sample content (all centralized here).
constexpr std::string_view kPreviewButton = "Botón real";
constexpr std::string_view kPreviewInput = "Escribe…";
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
constexpr std::string_view kContainerTitle = "Panel real";
constexpr std::string_view kContainerBody = "Containers";
constexpr std::string_view kEffectsLabel = "Efecto real";
constexpr std::string_view kMarkdownSource =
    "# Documento real\n\n"
    "Texto **markdown** renderizado por el componente.\n\n"
    "- Lista real\n"
    "- Segundo ítem\n";
constexpr std::string_view kPlaceholderText = "Markdown";
constexpr std::string_view kTerminalLine = "$ build";
constexpr std::string_view kTerminalCommand = "printf 'BambooUI\\nlisto\\n'";
constexpr std::string_view kTitlebarText = "Ventana real";
constexpr std::string_view kShakeLabel = "Error de validación";
constexpr std::string_view kThinkingLabel = "Pensando";
constexpr std::string_view kDriftLabel = "Fondo animado";
constexpr std::string_view kLiftLabel = "Levantar tarjeta";
constexpr std::string_view kHoverLabel = "Hover real";
constexpr std::string_view kTapLabel = "Tap real";
constexpr std::string_view kEnterLabel = "Fila real";
constexpr std::string_view kBreatheLabel = "Panel pulsante";
constexpr std::string_view kDragLabel = "Zona de drop";
constexpr std::string_view kScrollRowPrefix = "Fila ";
constexpr std::string_view kImageAsset = "assets/images/bamboo-garden.png";
constexpr std::string_view kGifAsset = "assets/images/bamboo-garden.gif";
constexpr std::string_view kIconAsset = "assets/icons/home.svg";

constexpr std::string_view kKeyFilter = "anim_gallery.filter";
constexpr std::string_view kKeyAuto = "anim_gallery.auto";
constexpr std::string_view kKeyTick = "anim_gallery.tick";
constexpr std::string_view kKeyCheckbox = "anim_gallery.checkbox";
constexpr std::string_view kKeySwitch = "anim_gallery.switch";
constexpr std::string_view kKeySlider = "anim_gallery.slider";
constexpr std::string_view kKeyInput = "anim_gallery.input";
constexpr std::string_view kKeyEditor = "anim_gallery.editor";
constexpr std::string_view kKeyStatePrefix = "anim_gallery.state.";
constexpr std::string_view kKeyValuePrefix = "anim_gallery.value.";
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
constexpr float kAutoResetPad = 0.06f;

constexpr std::string_view kThemeSurfaceAlt = "surface_alt";
constexpr std::string_view kThemeSurface = "surface";
constexpr std::string_view kThemeFg = "fg";
constexpr std::string_view kThemeMuted = "fg_muted";
constexpr std::string_view kThemePrimary = "primary";
constexpr std::string_view kThemePrimaryFg = "primary_fg";
constexpr std::string_view kThemeBorder = "border";
constexpr std::string_view kThemeDanger = "danger";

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

// ── Real-component helpers ──────────────────────────────────────────────────
// Registry create() applies the manifest's generic hover/press/click/loop/
// enter wiring to the component root. Each card owns the clip it demonstrates
// explicitly on its wrapper, so strip only the root's generic motion (not the
// component-internal state/caret/thumb wiring on children or builder steps).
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

// Real menu rows shared by contextmenu and select cards.
menu::ContextMenuProps make_menu_props() {
    menu::ContextMenuProps menu;
    menu.width = kPreviewMenuWidth;
    menu.padding = 4.0f;
    menu.gap = 2.0f;
    menu.item_height = kPreviewMenuItemH;
    menu.item_text_size = kPreviewMenuItemSize;
    menu.item_radius = 6.0f;
    menu.item_hover_background = std::string(kThemeSurfaceAlt);

    menu::MenuItem a;
    a.label = std::string(kMenuOptionA);
    a.value = "a";
    menu.items.push_back(a);

    menu::MenuItem b;
    b.label = std::string(kMenuOptionB);
    b.value = "b";
    b.shortcut = std::string(kMenuShortcutB);
    menu.items.push_back(b);

    menu::MenuItem sep;
    sep.separator = true;
    menu.items.push_back(sep);

    menu::MenuItem c;
    c.label = std::string(kMenuOptionC);
    c.value = "c";
    c.danger = true;
    menu.items.push_back(c);
    return menu;
}

std::shared_ptr<dynamicimage::DynamicTexture> gallery_dynamic_texture(const Theme& th) {
    static std::shared_ptr<dynamicimage::DynamicTexture> texture;
    if (texture) return texture;
    texture = std::make_shared<dynamicimage::DynamicTexture>();
    std::vector<uint8_t> pixels(size_t(kPreviewDriftFrames) * size_t(kPreviewDriftFrameH) * 4u);
    for (int y = 0; y < kPreviewDriftFrameH; ++y) {
        for (int x = 0; x < kPreviewDriftFrames; ++x) {
            const float fx = float(x) / float(kPreviewDriftFrames - 1);
            const float fy = float(y) / float(kPreviewDriftFrameH - 1);
            const float t = std::clamp(fx * 0.6f + fy * 0.4f, 0.0f, 1.0f);
            const Color c = mix(th.primary, th.surface_alt, t);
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

std::string asset_text(std::string_view path) {
    static std::set<std::string, std::less<>> cache;
    static std::map<std::string, std::string, std::less<>> texts;
    const std::string key(path);
    if (const auto it = texts.find(key); it != texts.end()) return it->second;
    std::ifstream stream(key, std::ios::binary);
    std::ostringstream out;
    if (stream) out << stream.rdbuf();
    texts[key] = out.str();
    (void)cache;
    return texts[key];
}

float stage_height_for(std::string_view scope, std::string_view trigger) {
    if (scope == "base") return kStageHBase;
    if (scope == "button" || scope == "checkbox" || scope == "switch" ||
        scope == "slider" || scope == "icon" || scope == "shapes") {
        return kStageHCompact;
    }
    if (scope == "input") return kStageHInput;
    if (scope == "multilineinput") return kStageHMulti;
    if (scope == "containers") return kStageHContainers;
    if (scope == "contextmenu") return kStageHMenu;
    if (scope == "select") return kStageHSelect;
    if (scope == "overlay") return kStageHOverlay;
    if (scope == "tooltip") return kStageHTooltip;
    if (scope == "code_editor") return kStageHCode;
    if (scope == "terminal") return kStageHTerminal;
    if (scope == "effects") return kStageHEffects;
    if (scope == "text") return kStageHText;
    if (scope == "markdown") return kStageHMarkdown;
    if (scope == "colorpicker") return kStageHColor;
    if (scope == "scroll") return kStageHScroll;
    if (scope == "dragdrop" || scope == "imagecontainer" || scope == "gifviewer" ||
        scope == "dynamicimage") {
        return kStageHMedia;
    }
    if (scope == "titlebar") return kStageHTitlebar;
    if (scope == "resize") return kStageHResize;
    if (scope == "global") {
        (void)trigger;
        return kStageHGlobal;
    }
    return kStageHCompact;
}

struct RealComponent {
    Element component;
    bool internal_trigger = false; // component already consumes this clip internally
    bool hover_style_card = false; // t-only hover clip interpolates the hover style
    bool toggleable_bool = false;  // checkbox-like real toggle
    bool slider_kind = false;
    bool editor_kind = false;
    std::string editor_name;
    bool custom_replay = false;    // Replay driven by state/API, not wrapper clip
};

std::string card_state_key(const anim::Clip& clip) {
    return std::string(kKeyStatePrefix) + clip.id;
}

std::string card_value_key(const anim::Clip& clip) {
    return std::string(kKeyValuePrefix) + clip.id;
}

RealComponent build_real_component(Ui& ui, const anim::Clip& clip,
                                   const std::string& trigger) {
    const Theme& th = ui.theme();
    const std::string scope = clip.scope;
    const std::string state_key = card_state_key(clip);
    const std::string value_key = card_value_key(clip);
    RealComponent out;

    if (scope == "global") {
        // Global clips are shown on real components that fit their intent,
        // derived from role/trigger/channels (never from the clip id).
        if (clip.role == "enter" || trigger == "enter") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight + 18.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_md)).set("scroll", false));
            for (int i = 0; i < 3; ++i) {
                panel.child(create_clean(ui, "text",
                    Props{}.set("value", std::string(kEnterLabel) + " " + std::to_string(i + 1))
                        .set("size", double(kPreviewTextSize - 2.0f))));
            }
            out.component = panel;
        } else if (clip.role == "transition" ||
                   (trigger == "hover" && !clip.paints_motion())) {
            Element button = create_clean(
                ui, "button",
                Props{}.set("value", std::string(kHoverLabel)).set("fit_content", true));
            out.component = button;
            out.hover_style_card = true;
            out.custom_replay = true;
        } else if (trigger == "loop" && clip.channel("offset_x") &&
                   clip.channel("offset_y")) {
            Element field = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewDriftW))
                    .set("height", double(kPreviewDriftH))
                    .set("padding", double(kPreviewGlobalPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_lg)).set("scroll", false));
            Element circle = create_clean(
                ui, "shapes",
                Props{}.set("shape", "circle").set("width", double(kPreviewDriftShape))
                    .set("height", double(kPreviewDriftShape))
                    .set("fill", std::string(kThemePrimary))
                    .set("stroke", std::string(kThemePrimary)).set("thickness", 0.0));
            field.child(circle);
            field.child(create_clean(ui, "text",
                Props{}.set("value", std::string(kDriftLabel)).set("size", double(kPreviewTextSize))));
            out.component = field;
        } else if (trigger == "click" && clip.channel("offset_x")) {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight - 12.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeDanger))
                    .set("radius", double(th.radius_md)).set("scroll", false));
            Element error = create_clean(
                ui, "text",
                Props{}.set("value", std::string(kShakeLabel))
                    .set("size", double(kPreviewTextSize)).set("weight", "semibold"));
            error.text_color(th.danger);
            panel.child(error);
            out.component = panel;
        } else if (trigger == "click") {
            Element button = create_clean(
                ui, "button",
                Props{}.set("value", std::string(kTapLabel)).set("fit_content", true));
            out.component = button;
        } else if (clip.role == "state") {
            Element row = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight - 18.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("direction", "row").set("align", "center")
                    .set("justify", "center")
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_xl)).set("scroll", false));
            for (int i = 0; i < 3; ++i) {
                row.child(create_clean(
                    ui, "shapes",
                    Props{}.set("shape", "circle").set("width", double(kPreviewThinkDot))
                        .set("height", double(kPreviewThinkDot))
                        .set("fill", std::string(kThemePrimary))
                        .set("stroke", std::string(kThemePrimary)).set("thickness", 0.0)));
            }
            row.child(create_clean(ui, "text",
                Props{}.set("value", std::string(kThinkingLabel))
                    .set("size", double(kPreviewTextSize - 1.0f))));
            out.component = row;
        } else if (trigger == "loop") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight - 12.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("justify", "center")
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_md)).set("scroll", false));
            panel.child(create_clean(ui, "text",
                Props{}.set("value", std::string(kBreatheLabel))
                    .set("size", double(kPreviewTextSize))));
            out.component = panel;
        } else if (trigger == "hover") {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight - 12.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("justify", "center")
                    .set("background", std::string(kThemeSurface))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_md)).set("scroll", false));
            panel.child(create_clean(ui, "text",
                Props{}.set("value", std::string(kLiftLabel))
                    .set("size", double(kPreviewTextSize))));
            out.component = panel;
        } else {
            Element panel = create_clean(
                ui, "containers",
                Props{}.set("width", double(kPreviewContainerWidth))
                    .set("height", double(kPreviewContainerHeight - 12.0f))
                    .set("padding", double(kPreviewContainerPad))
                    .set("gap", double(kPreviewContainerGap))
                    .set("justify", "center")
                    .set("background", std::string(kThemeSurfaceAlt))
                    .set("border", true).set("border_color", std::string(kThemeBorder))
                    .set("radius", double(th.radius_md)).set("scroll", false));
            panel.child(create_clean(ui, "text",
                Props{}.set("value", std::string(kContainerTitle))
                    .set("size", double(kPreviewTextSize))));
            out.component = panel;
        }
        return out;
    }

    if (scope == "base") {
        Element base = create_clean(
            ui, "base",
            Props{}.set("padding", double(kPreviewContainerPad))
                .set("gap", double(kPreviewContainerGap)).set("scroll", false));
        base.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kBaseTitle)).set("size", 14.0)
                .set("weight", "semibold")));
        out.component = base;
    } else if (scope == "button") {
        out.component = create_clean(
            ui, "button",
            Props{}.set("value", std::string(kPreviewButton)).set("fit_content", true));
    } else if (scope == "checkbox") {
        const bool checked = ui.state().get_bool(state_key, true);
        Element cb = create_clean(
            ui, "checkbox",
            Props{}.set("checked", checked).set("size", double(kPreviewCheckboxSize))
                .set("background", std::string(kThemeSurfaceAlt))
                .set("border_color", std::string(kThemePrimary))
                .set("border_width", 1.5));
        cb.on_click([&ui, state_key, checked] {
            ui.state().set_bool(state_key, !checked);
            ui.request_repaint();
        });
        out.component = cb;
        out.toggleable_bool = true;
    } else if (scope == "switch") {
        const bool checked = ui.state().get_bool(state_key, true);
        Element sw = create_clean(ui, "switch", Props{}.set("checked", checked));
        sw.on_click([&ui, state_key, checked] {
            ui.state().set_bool(state_key, !checked);
            ui.request_repaint();
        });
        out.component = sw;
        out.toggleable_bool = true;
    } else if (scope == "slider") {
        const double value = double(ui.state().get_float(value_key, kSliderMid));
        Element slider = create_clean(
            ui, "slider",
            Props{}.set("value", value).set("min", 0.0).set("max", 100.0)
                .set("width", double(kPreviewSliderWidth))
                .set("height", double(kPreviewSliderHeight)));
        slider.on_drag([&ui, value_key](float normalized) {
            ui.state().set_float(value_key,
                                 std::clamp(normalized, 0.0f, 1.0f) * 100.0f);
        });
        out.component = slider;
        out.slider_kind = true;
        out.internal_trigger = trigger == "hover" || trigger == "press";
    } else if (scope == "input") {
        const std::string name = std::string(kInputNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "input",
            Props{}.set("name", name).set("value", ui.state().get_string(name, ""))
                .set("placeholder", std::string(kPreviewInput))
                .set("width", double(kPreviewInputWidth))
                .set("height", double(kPreviewInputHeight))
                .set("size", 13.0));
    } else if (scope == "multilineinput") {
        const std::string name = std::string(kMultiNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "multilineinput",
            Props{}.set("name", name).set("value", ui.state().get_string(name, ""))
                .set("placeholder", std::string(kPreviewMultiline))
                .set("width", double(kPreviewMultiWidth))
                .set("height", double(kPreviewMultiHeight))
                .set("size", 13.0));
    } else if (scope == "text") {
        out.component = create_clean(
            ui, "text",
            Props{}.set("value", std::string(kPreviewTextLine))
                .set("size", double(kPreviewTextSize)));
    } else if (scope == "select") {
        select::SelectProps sp;
        sp.name = std::string(kSelectNamePrefix) + clip.id;
        sp.placeholder = std::string(kPreviewSelect);
        sp.width = kPreviewSelectWidth;
        sp.height = kPreviewSelectHeight;
        sp.text_size = kPreviewSelectText;
        sp.menu = make_menu_props();
        const std::string value_key_sel = std::string(kKeyValuePrefix) + sp.name;
        sp.value = ui.state().get_string(value_key_sel, "");
        sp.on_change = [&ui, value_key_sel](std::string picked) {
            ui.state().set_string(value_key_sel, picked);
        };
        out.component = select::build(ui, sp);
        reset_root_animation(out.component);
        out.internal_trigger = trigger == "enter";
    } else if (scope == "contextmenu") {
        out.component = menu::build(make_menu_props());
        reset_root_animation(out.component);
    } else if (scope == "overlay") {
        Element overlay = create_clean(
            ui, "overlay",
            Props{}.set("index", 0.0).set("visible", true)
                .set("width", double(kPreviewOverlayW))
                .set("height", double(kPreviewOverlayH))
                .set("padding", double(kPreviewOverlayPad))
                .set("gap", double(kPreviewOverlayGap))
                .set("direction", "column").set("align", "start")
                .set("justify", "center")
                .set("background", std::string(kThemeSurfaceAlt))
                .set("opacity", 1.0).set("border", true)
                .set("border_color", std::string(kThemePrimary))
                .set("radius", double(th.radius_md))
                .set("state_key", std::string(kOverlayKeyPrefix) + clip.id));
        overlay.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kOverlayTitle))
                .set("size", double(kPreviewTextSize)).set("weight", "semibold")));
        overlay.child(create_clean(
            ui, "button",
            Props{}.set("value", std::string(kOverlayAction)).set("compact", true)
                .set("height", double(kReplayHeight)).set("fit_content", true)));
        out.component = overlay;
    } else if (scope == "tooltip") {
        out.component = create_clean(
            ui, "tooltip",
            Props{}.set("value", std::string(kPreviewTooltip))
                .set("size", double(kPreviewTooltipSize)));
    } else if (scope == "dragdrop") {
        Element zone = create_clean(
            ui, "dragdrop",
            Props{}.set("mode", "target").set("key", std::string(kDragKeyPrefix) + clip.id)
                .set("group", "gallery").set("accepts", "*")
                .set("width", double(kPreviewMediaW - 30.0f))
                .set("height", double(kPreviewMediaH - 36.0f))
                .set("padding", double(kPreviewContainerPad))
                .set("align", "center").set("justify", "center")
                .set("background", std::string(kThemeSurfaceAlt))
                .set("border", true).set("border_color", std::string(kThemePrimary))
                .set("radius", double(th.radius_md)));
        zone.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kDragLabel))
                .set("size", double(kPreviewTextSize - 1.0f))));
        out.component = zone;
    } else if (scope == "code_editor") {
        const std::string name = std::string(kEditorNamePrefix) + clip.id;
        Element editor = ui.components().create(
            "code_editor", ui,
            Props{}.set("name", name).set("value", std::string(kSampleCode))
                .set("size", double(kPreviewEditorFont))
                .set("caret_animation", 1.0).set("caret_line_animation", 1.0)
                .set("minimap", false).set("auto_pair", false)
                .set("whitespace", "none").set("scrollbar", "hidden"));
        reset_root_animation(editor);
        out.component = editor;
        out.editor_kind = true;
        out.editor_name = name;
        out.internal_trigger = trigger == "loop" || trigger == "state";
        out.custom_replay = trigger == "loop" || trigger == "state";
    } else if (scope == "resize") {
        Element handle = create_clean(
            ui, "resize",
            Props{}.set("axis", "horizontal").set("handle", "hairline")
                .set("thickness", double(kPreviewResizeLineThickness))
                .set("line_color", std::string(kThemePrimary))
                .set("line_thickness", 0.0)
                .set("animated", false).set("key", std::string(kResizeKeyPrefix) + clip.id));
        out.component = handle;
    } else if (scope == "scroll") {
        Element scroll = create_clean(
            ui, "scroll",
            Props{}.set("width", double(kPreviewScrollW))
                .set("height", double(kPreviewScrollH))
                .set("padding", double(kPreviewScrollPad))
                .set("gap", double(kPreviewScrollGap))
                .set("scroll", true).set("scrollbar", "always")
                .set("key", std::string(kScrollKeyPrefix) + clip.id));
        for (int i = 0; i < kPreviewScrollRows; ++i) {
            scroll.child(create_clean(
                ui, "text",
                Props{}.set("value", std::string(kScrollRowPrefix) + std::to_string(i + 1))
                    .set("size", double(kPreviewScrollText))));
        }
        out.component = scroll;
    } else if (scope == "terminal") {
        const std::string name = std::string(kTerminalNamePrefix) + clip.id;
        out.component = create_clean(
            ui, "terminal",
            Props{}.set("name", name).set("command", std::string(kTerminalCommand))
                .set("cols", double(kPreviewTerminalCols))
                .set("rows", double(kPreviewTerminalRows))
                .set("font_size", double(kPreviewTerminalFont))
                .set("padding", double(kPreviewTerminalPad)));
    } else if (scope == "effects") {
        Element fx = create_clean(
            ui, "effects",
            Props{}.set("kind", "border_beam").set("border_width", 1.5)
                .set("glow", 8.0).set("glow_strength", 0.5)
                .set("beam_from", std::string(kThemePrimary))
                .set("beam_to", std::string(kThemeSurfaceAlt)));
        Element content = create_clean(
            ui, "containers",
            Props{}.set("padding", double(kPreviewContainerPad))
                .set("gap", double(kPreviewContainerGap))
                .set("background", std::string(kThemeSurfaceAlt))
                .set("radius", double(th.radius_md)).set("scroll", false));
        content.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kEffectsLabel))
                .set("size", double(kPreviewTextSize))));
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
                .set("background", std::string(kThemeSurfaceAlt))
                .set("border", true).set("border_color", std::string(kThemeBorder))
                .set("radius", double(th.radius_md)).set("scroll", false));
        panel.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kContainerTitle))
                .set("size", double(kPreviewTextSize)).set("weight", "semibold")));
        panel.child(create_clean(
            ui, "text",
            Props{}.set("value", std::string(kContainerBody))
                .set("size", double(kPreviewTextSize - 2.0f))));
        out.component = panel;
    } else if (scope == "colorpicker") {
        out.component = create_clean(
            ui, "colorpicker",
            Props{}.set("width", double(kPreviewColorWidth))
                .set("show_alpha", false).set("show_presets", true)
                .set("state_key", std::string(kColorNamePrefix) + clip.id));
    } else if (scope == "icon") {
        std::string svg = asset_text(kIconAsset);
        if (svg.empty()) svg = "<svg viewBox='0 0 24 24'><circle cx='12' cy='12' r='8'/></svg>";
        out.component = create_clean(
            ui, "icon",
            Props{}.set("name", svg).set("size", double(kPreviewIconSize))
                .set("color", std::string(kThemePrimary)));
    } else if (scope == "shapes") {
        out.component = create_clean(
            ui, "shapes",
            Props{}.set("shape", "circle").set("width", double(kPreviewShapeSize))
                .set("height", double(kPreviewShapeSize))
                .set("fill", std::string(kThemePrimary))
                .set("stroke", std::string(kThemePrimary)).set("thickness", 0.0));
    } else if (scope == "imagecontainer") {
        out.component = create_clean(
            ui, "imagecontainer",
            Props{}.set("src", std::string(kImageAsset))
                .set("width", double(kPreviewMediaW))
                .set("height", double(kPreviewMediaH))
                .set("fit", "cover").set("radius", double(th.radius_sm))
                .set("border", true).set("border_color", std::string(kThemeBorder)));
    } else if (scope == "gifviewer") {
        out.component = create_clean(
            ui, "gifviewer",
            Props{}.set("src", std::string(kGifAsset))
                .set("width", double(kPreviewMediaW))
                .set("height", double(kPreviewMediaH))
                .set("fit", "cover").set("radius", double(th.radius_sm))
                .set("border", true).set("border_color", std::string(kThemeBorder)));
    } else if (scope == "dynamicimage") {
        dynamicimage::DynamicImageProps dp;
        dp.texture = gallery_dynamic_texture(th);
        dp.width = kPreviewMediaW;
        dp.height = kPreviewMediaH;
        dp.radius = th.radius_sm;
        dp.border = true;
        dp.border_color = std::string(kThemeBorder);
        dp.background = std::string(kThemeSurfaceAlt);
        out.component = dynamicimage::build(dp);
        reset_root_animation(out.component);
    } else if (scope == "markdown") {
        out.component = create_clean(
            ui, "markdown",
            Props{}.set("source", std::string(kMarkdownSource))
                .set("streaming", false).set("selectable", false));
    } else if (scope == "titlebar") {
        Element bar = create_clean(
            ui, "titlebar",
            Props{}.set("title", std::string(kTitlebarText))
                .set("height", double(kPreviewTitlebarH)));
        clear_click_handlers(bar.id());
        out.component = bar;
        out.internal_trigger = trigger == "hover";
    } else {
        // Unknown/future scope: still show the real component registered under
        // that scope id with manifest defaults, never a hand-drawn mock.
        out.component = create_clean(ui, scope, Props{});
    }
    return out;
}

Element wrap_mount(Ui& ui, const anim::Clip& clip, const std::string& trigger,
                   Element content) {
    const std::string& scope = clip.scope;
    (void)trigger;
    Element mount = div();
    mount.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
    if (scope == "markdown" || scope == "select") {
        mount.items_start().pt(kStagePadSmall);
    } else if (scope == "resize") {
        mount.items_center();
    } else if (scope == "titlebar") {
        mount.items_center();
    }
    mount.child(content);
    return mount;
}

Element build_card(Ui& ui, const anim::Clip& clip, bool auto_fire) {
    const Theme& th = ui.theme();
    const std::string player_component = clip.scope == "global" ? "gallery" : clip.scope;
    const std::string trigger = clip.trigger.empty() ? clip.role : clip.trigger;
    const std::string_view trigger_label = trigger_es(trigger);
    const std::string scope = clip.scope;
    const bool is_state = trigger == "state";
    const bool is_exit = trigger == "exit";
    const std::string state_key = card_state_key(clip);
    const std::string value_key = card_value_key(clip);
    const std::string editor_name = std::string(kEditorNamePrefix) + clip.id;
    const std::string caret_toggle_key = std::string(kKeyEditorCaretPrefix) + clip.id;
    const bool editor_api_replay =
        scope == "code_editor" && (trigger == "state" || trigger == "loop");
    const bool state_bool_card =
        is_state && (scope == "checkbox" || scope == "switch");
    const bool state_slider_card = is_state && scope == "slider";
    const bool hover_style_card =
        trigger == "hover" && !clip.paints_motion();
    const bool driven_exit_card = is_exit;
    const bool select_menu_card = scope == "select" && trigger == "enter";
    const std::string select_open_key =
        std::string(kSelectNamePrefix) + clip.id + ".open";

    // Auto-play advances stateful real components once per tick.
    if (auto_fire) {
        if (state_bool_card) {
            ui.state().set_bool(state_key, !ui.state().get_bool(state_key, true));
        } else if (state_slider_card) {
            const float cur = ui.state().get_float(value_key, kSliderMid);
            ui.state().set_float(value_key, cur < kSliderMid ? kSliderHigh : kSliderLow);
        } else if (editor_api_replay) {
            const int next = 1 - ui.state().get_int(caret_toggle_key, 0);
            ui.state().set_int(caret_toggle_key, next);
            code_editor::reveal_offset(ui, editor_name,
                                       next ? kCaretOffsetBInt : kCaretOffsetAInt);
        } else if (driven_exit_card) {
            ui.state().set_bool(state_key, true);
            ui.schedule_after(double(clip.duration) + kAutoResetPad, [&ui, state_key] {
                ui.state().set_bool(state_key, false);
                ui.request_repaint();
            });
        } else if (hover_style_card) {
            ui.state().set_bool(state_key, true);
            ui.schedule_after(double(clip.duration) + kAutoResetPad, [&ui, state_key] {
                ui.state().set_bool(state_key, false);
                ui.request_repaint();
            });
        } else if (select_menu_card) {
            ui.state().set_bool(select_open_key,
                                !ui.state().get_bool(select_open_key, false));
        }
    }

    const bool exit_on = ui.state().get_bool(state_key, false);
    AnimStep exit_step(1.0f);
    std::string exit_anim_key;
    if (driven_exit_card && ui.anim().live()) {
        exit_step = ui.anim().play(player_component, "exit:" + clip.id, clip.id,
                                   exit_on ? 1.0f : 0.0f);
        exit_anim_key = exit_step.key();
        if (auto_fire && !exit_anim_key.empty()) {
            ui.anim().snap(exit_anim_key, 0.0f);
            ui.anim().set_target(exit_anim_key, 1.0f);
            exit_step = ui.anim().sample(exit_anim_key);
        }
    }

    bool hover_on = ui.state().get_bool(state_key, false);
    AnimStep hover_style_step(1.0f);
    std::string hover_style_key;
    if (hover_style_card && ui.anim().live()) {
        hover_style_step = ui.anim().play(player_component, "hoverstyle:" + clip.id,
                                          clip.id, hover_on ? 1.0f : 0.0f);
        hover_style_key = hover_style_step.key();
        if (auto_fire && !hover_style_key.empty()) {
            ui.anim().snap(hover_style_key, 0.0f);
            ui.anim().set_target(hover_style_key, 1.0f);
            hover_style_step = ui.anim().sample(hover_style_key);
        }
    }

    RealComponent real = build_real_component(ui, clip, trigger);
    if (!real.component.valid()) real.component = div();

    if (hover_style_card) {
        real.component.hover_transition(clip.id);
        Node& node = detail::frame().node(real.component.id());
        node.hover_mix = std::clamp(hover_style_step.t(), 0.0f, 1.0f);
    }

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

    const float stage_h = stage_height_for(scope, trigger);
    const Color stage_bg = scope == "resize" ? th.bg : th.surface_alt;
    Element stage = div();
    stage.flex().items_center().justify_center().w(pct(100.0f)).h(px(stage_h))
        .rounded(kStageRadius).bg(stage_bg)
        .border(kThinBorder, th.border).clip().shrink(0.0f);

    Element mount = wrap_mount(ui, clip, trigger, real.component);

    std::string replay_key;
    bool has_custom_replay = false;
    std::function<void()> replay_action;

    if (state_bool_card) {
        stage.child(mount);
        has_custom_replay = true;
        replay_action = [&ui, state_key, checked = ui.state().get_bool(state_key, true)] {
            ui.state().set_bool(state_key, !checked);
            ui.request_repaint();
        };
    } else if (state_slider_card) {
        stage.child(mount);
        has_custom_replay = true;
        replay_action = [&ui, value_key] {
            const float cur = ui.state().get_float(value_key, kSliderMid);
            ui.state().set_float(value_key, cur < kSliderMid ? kSliderHigh : kSliderLow);
            ui.request_repaint();
        };
    } else if (editor_api_replay) {
        stage.child(mount);
        has_custom_replay = true;
        replay_action = [&ui, caret_toggle_key, editor_name] {
            const int next = 1 - ui.state().get_int(caret_toggle_key, 0);
            ui.state().set_int(caret_toggle_key, next);
            code_editor::reveal_offset(ui, editor_name,
                                       next ? kCaretOffsetBInt : kCaretOffsetAInt);
            ui.request_repaint();
        };
    } else if (select_menu_card) {
        stage.child(mount);
        has_custom_replay = true;
        replay_action = [&ui, select_open_key] {
            ui.state().set_bool(select_open_key,
                                !ui.state().get_bool(select_open_key, false));
            ui.request_repaint();
        };
    } else if (driven_exit_card) {
        Element inner = div();
        inner.flex().items_center().justify_center().w(pct(100.0f)).h(pct(100.0f));
        inner.child(mount);
        const float phase = std::clamp(exit_step.t(), 0.0f, 1.0f);
        inner.opacity(clip.sample("opacity", phase, 1.0f));
        inner.anim_scale(clip.sample("scale", phase, 1.0f));
        inner.anim_offset(clip.sample("offset_x", phase, 0.0f),
                          clip.sample("offset_y", phase, 0.0f));
        stage.child(inner);
        stage.cursor(Cursor::Hand);
        stage.on_click([&ui, state_key, exit_on] {
            ui.state().set_bool(state_key, !exit_on);
            ui.request_repaint();
        });
        has_custom_replay = true;
        replay_key = exit_anim_key;
        replay_action = [&ui, exit_anim_key, state_key] {
            if (!exit_anim_key.empty()) {
                ui.anim().snap(exit_anim_key, 0.0f);
                ui.anim().set_target(exit_anim_key, 1.0f);
            }
            ui.state().set_bool(state_key, true);
            ui.request_repaint();
        };
    } else if (hover_style_card) {
        stage.child(mount);
        stage.cursor(Cursor::Hand);
        stage.on_click([&ui, state_key, hover_on] {
            ui.state().set_bool(state_key, !hover_on);
            ui.request_repaint();
        });
        has_custom_replay = true;
        replay_key = hover_style_key;
        replay_action = [&ui, hover_style_key, state_key] {
            if (!hover_style_key.empty()) {
                ui.anim().snap(hover_style_key, 0.0f);
                ui.anim().set_target(hover_style_key, 1.0f);
            }
            ui.state().set_bool(state_key, true);
            ui.request_repaint();
        };
    } else {
        // Trigger layer: the real component with its clip wired for real
        // interaction (hover/press/click/loop/enter) on a transparent wrapper.
        Element trigger_layer = div();
        trigger_layer.flex().items_center().justify_center()
            .w(pct(100.0f)).h(pct(100.0f));
        trigger_layer.child(mount);
        std::string trigger_key;
        if (ui.anim().live() && !real.internal_trigger) {
            const std::string role = "gallery:" + clip.id;
            AnimStep trig{};
            if (trigger == "hover" && clip.paints_motion()) {
                trig = anim::motion_hover(ui, trigger_layer, player_component, role, clip.id);
            } else if (trigger == "press") {
                trig = anim::motion_press(ui, trigger_layer, player_component, role, clip.id);
            } else if (trigger == "click") {
                trig = anim::motion_click(ui, trigger_layer, player_component, role, clip.id, false);
            } else if (trigger == "toggle") {
                trig = anim::motion_click(ui, trigger_layer, player_component, role, clip.id, true);
            } else if (trigger == "loop") {
                trig = anim::motion_loop(ui, trigger_layer, player_component, role, clip.id);
            } else if (trigger == "enter") {
                trig = anim::motion_enter(ui, trigger_layer, player_component, role, clip.id);
            }
            trigger_key = trig.key();
        }
        // A progress clip whose opacity starts at 0 hides everything at rest;
        // drive Replay through the trigger player instead of wrapping the
        // component in a second always-hidden layer.
        const bool hide_at_rest =
            !clip.direct && clip.sample("opacity", 0.0f, 1.0f) < 0.999f;
        if (hide_at_rest) {
            stage.child(trigger_layer);
            replay_key = trigger_key;
            if (!replay_key.empty() && auto_fire) {
                ui.anim().snap(replay_key, 0.0f);
                ui.anim().set_target(replay_key, 1.0f);
                ui.schedule_after(double(clip.duration) + kAutoResetPad,
                                  [&ui, replay_key] {
                    ui.anim().snap(replay_key, 0.0f);
                    ui.request_repaint();
                });
            }
        } else {
            Element replay_layer = div();
            replay_layer.flex().items_center().justify_center()
                .w(pct(100.0f)).h(pct(100.0f));
            replay_layer.child(trigger_layer);
            const AnimStep replay = anim::motion_manual(
                ui, replay_layer, player_component, "replay:" + clip.id, clip.id);
            replay_key = replay.key();
            if (!replay_key.empty() && auto_fire) {
                ui.anim().snap(replay_key, 0.0f);
                ui.anim().set_target(replay_key, 1.0f);
                ui.schedule_after(double(clip.duration) + kAutoResetPad,
                                  [&ui, replay_key] {
                    ui.anim().snap(replay_key, 0.0f);
                    ui.request_repaint();
                });
            }
            stage.child(replay_layer);
        }
    }

    card.child(stage);

    if (has_custom_replay || !replay_key.empty()) {
        Element replay_btn = action_button(ui, kReplay, kReplayHeight, kSmallSize,
                                           kThemeSurfaceAlt, kThemeFg);
        if (replay_action) {
            replay_btn.on_click([action = replay_action, &ui] {
                action();
                ui.request_repaint();
            });
        } else {
            replay_btn.on_click([&ui, replay_key] {
                ui.anim().snap(replay_key, 0.0f);
                ui.anim().set_target(replay_key, 1.0f);
                ui.request_repaint();
            });
        }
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

    Element real_button = ui.components().create(
        "button", ui, Props{}.set("value", std::string(kRealButton)).set("fit_content", true));
    row.child(real_button);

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

    const bool on = ui.state().get_bool(kKeySwitch, true);
    Element sw = ui.components().create("switch", ui, Props{}.set("checked", on));
    sw.on_click([&ui] {
        ui.state().set_bool(kKeySwitch, !ui.state().get_bool(kKeySwitch, true));
    });
    Element sw_cell = div();
    sw_cell.flex().items_center().gap(kCardGap).child(sw)
        .child(label(ui, kRealSwitch, kSmallSize, th.fg_muted, false));
    row.child(sw_cell);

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

    root.child(label(ui, kTitle, kTitleSize, th.fg, false));
    std::set<std::string, std::less<>> scope_set;
    for (const anim::Clip* clip : clips) scope_set.insert(clip->scope);
    std::string subtitle = std::to_string(clips.size()) + " clips · " +
                           std::to_string(scope_set.size()) + " ámbitos · datos desde animations/*.json";
    root.child(label(ui, subtitle, kSubtitleSize, th.fg_muted, true));
    root.child(label(ui, kHint, kSmallSize, th.fg_muted, true));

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

    root.child(build_real_components(ui));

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
