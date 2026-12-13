#include "CodeEditorUi.hpp"

#include "../logic/decorations/registry.hpp"
#include "../logic/editor_state.hpp"
#include "input/commands.hpp"
#include "viewport/viewport.hpp"

#include <bamboo/components/scroll/ScrollApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>

namespace bamboo::code_editor::ui {

namespace {

using namespace logic;

void sync_host_value(EditorState& state, const CodeEditorProps& props) {
    if (!state.has_synced) {
        state.buffer.set_text(props.value);
        state.selection.collapse(0);
        state.synced_value = props.value;
        state.has_synced = true;
        return;
    }
    // The host loaded new content only when the buffer is not carrying user
    // edits (buffer still equals the last accepted host value).
    if (props.value != state.synced_value && state.buffer.text() == state.synced_value) {
        state.buffer.set_text(props.value);
        state.selection.collapse(0);
        state.undo.clear();
        state.motion.goal_valid = false;
        state.synced_value = props.value;
        // Reloading a document is a jump, not a caret move: do not slide.
        state.caret_anim_valid = false;
    }
}

} // namespace

Element build(Ui& ui, const CodeEditorProps& props_in) {
    CodeEditorProps props = props_in;
    if (props.name.empty()) props.name = "code_editor";
    EditorState& state = editor_state_for(props.name);
    // Zoom scales the host's base size for everything built below (lines,
    // gutter, hit-testing, virtual row height); last_font_size tracks the
    // effective size so reveal/zoom math stays in built pixels.
    if (props.size > 0.0f) props.size *= state.zoom;
    state.last_font_size = props.size;
    // The editor always renders in a mono font by default: an explicit props
    // family wins, otherwise the engine-wide editor default applies (the
    // embedded Obel Mono chain unless the host changed it via the API).
    props.font_family = resolve_editor_font_family(props.font_family, state);
    state.effective_font_family = props.font_family;
    if (state.selection_bezier_override)
        props.selection_bezier = *state.selection_bezier_override;
    state.effective_selection_bezier = props.selection_bezier;
    if (state.whitespace_override) props.whitespace = *state.whitespace_override;
    state.effective_whitespace = props.whitespace;
    if (state.caret_animation_override) props.caret_animation = *state.caret_animation_override;
    if (state.caret_line_animation_override)
        props.caret_line_animation = *state.caret_line_animation_override;
    // Turning either motion on starts a fresh player: the first caret draw
    // must land on the text, not slide from wherever the caret was before.
    if (state.effective_caret_animation != props.caret_animation ||
        state.effective_caret_line_animation != props.caret_line_animation) {
        state.caret_anim_valid = false;
    }
    state.effective_caret_animation = props.caret_animation;
    state.effective_caret_line_animation = props.caret_line_animation;
    // Auto-pairing seeds from props.auto_pair until the host configures
    // rules through the public API (which marks the engine as touched).
    if (!state.autopair.user_touched()) state.autopair.set_enabled(props.auto_pair);
    sync_host_value(state, props);
    // Public editor actions (context menu undo/redo/cut/paste) need the same
    // host notification path as keyboard edits and the read-only policy.
    state.on_change = props.on_change;
    state.read_only = props.read_only;

    if (state.syntax.provider() != props.syntax_provider || state.lang_seen != props.syntax) {
        state.syntax.set_provider(props.syntax_provider, props.syntax);
        state.provider_seen = props.syntax_provider;
        state.lang_seen = props.syntax;
        state.decorations = decorations::make_decorations(state.syntax, state.underlines);
        state.syntax_seen_revision = UINT32_MAX;
    }
    if (state.syntax.has_parser() && state.syntax.parsed_revision() != state.buffer.revision()) {
        state.syntax.on_buffer_changed(state.buffer);
        for (auto& decoration : state.decorations) {
            decoration->on_buffer_changed(state.buffer.dirty_start(),
                                          state.buffer.dirty_end());
        }
        state.syntax_seen_revision = state.buffer.revision();
    }
    // Tag completion is part of the language config (HTML-like languages),
    // not a global default: C++ must not turn `<int>` into `</int>`. Read it
    // after set_provider so the first frame already has the right policy.
    state.autopair.set_tag_pairs(state.syntax.config().tag_pairs);

    const Theme& theme = ui.theme();
    // Negative asks the theme for the input radius; 0 is square. The host can
    // pass its container radius here so the editor sits flush inside a card.
    // Each corner can override the general radius (-1 = inherit, 0 = square):
    // e.g. a tab under a breadcrumb bar has square top corners and rounded
    // bottom ones.
    const float base_radius = props.radius < 0.0f ? theme.radius_input : props.radius;
    const auto corner = [base_radius](float value) {
        return value < 0.0f ? base_radius : value;
    };
    const float radius_tl = corner(props.radius_tl);
    const float radius_tr = corner(props.radius_tr);
    const float radius_br = corner(props.radius_br);
    const float radius_bl = corner(props.radius_bl);
    auto round_editor = [&](Element& el) {
        el.rounded_tl(radius_tl).rounded_tr(radius_tr).rounded_br(radius_br).rounded_bl(radius_bl);
    };

    Element root = div().flex_row().size_full().bg(theme.surface);
    round_editor(root);
    root.key(props.name);
    root.focusable();
    root.clip();
    input::attach_pointer(root, state, ui, props);
    root.on_key([&state, &ui, props](int key, int action, int mods) {
        const bool handled = input::handle_key(state, ui, props, key, action, mods);
        if (handled) input::reveal_caret(ui, props, state);
        return handled;
    });
    root.on_char([&state, &ui, props](unsigned int codepoint) {
        const bool handled = input::handle_char(state, ui, props, codepoint);
        if (handled) input::reveal_caret(ui, props, state);
        return handled;
    });

    auto [gutter, lines] = viewport::build_columns(ui, props, state, theme);
    // The gutter lives inside the scroll content so rect-shifted scrolling
    // (no rebuild) keeps numbers glued to their lines.
    Element content = div().flex_row();
    content.child(gutter);
    content.child(lines);

    bamboo::scroll::ScrollProps scroll;
    scroll.key = props.name + "::scroll";
    scroll.axis = ScrollAxis::Both;
    scroll.reserve_space = false;
    Element viewport_el = bamboo::scroll::build(scroll);
    viewport_el.grow(1.0f).full_width().bg(theme.surface);
    round_editor(viewport_el);
    viewport_el.virtualized(true)
        .virtual_row_height(viewport::line_height_for(props.size))
        .virtual_overscan_rows(float(viewport::kOverscanLines));
    viewport_el.child(content);
    root.child(viewport_el);

    return root;
}

} // namespace bamboo::code_editor::ui
