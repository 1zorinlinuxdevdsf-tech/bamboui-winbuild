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

// Code editor card: spaces and tabs are painted by the editor's
// WhitespaceDecoration, never by the line painter. The buttons switch the
// per-editor mode through the public API; selecting text shows the markers.

#include "cards.hpp"

#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/ui/cursor.hpp>

#include <string>

using namespace bamboo;

namespace text_example {
namespace {

constexpr const char* kSample =
    "#include <cstdio>\n"
    "\n"
    "int main() {\n"
    "    int answer = 42;      // cuatro espacios\n"
    "\tstd::printf(\"%d\\n\", answer);\n"
    "    if (answer > 0) {\n"
    "        return 0;\n"
    "    }\n"
    "}\n";

} // namespace

Element code_editor_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Code editor · espacios y tabs como decorations"));

    Element hint = text("Seleccioná texto, o activá All para verlos en todo el archivo.");
    hint.text_size(11.0f).text_color(t.fg_muted).leading(1.45f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    card.child(std::move(hint));

    const int mode = ui.state().get_int("ce_ws_mode", 1);
    Element buttons = row().w(pct(100.0f)).gap(6.0f);
    const char* labels[] = {"Off", "Selection", "All"};
    for (int i = 0; i < 3; ++i) {
        Element button = div().px(10.0f).py(4.0f).rounded(7.0f).cursor(Cursor::Hand)
                             .bg(with_alpha(t.primary, mode == i ? 0.20f : 0.06f));
        Element label = text(labels[i]);
        label.text_size(11.5f).font_weight(FontWeight::SemiBold)
            .text_color(mode == i ? t.primary : t.fg_muted)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        button.child(std::move(label));
        button.on_click([&ui, i]() {
            ui.state().set_int("ce_ws_mode", i);
            code_editor::set_editor_whitespace(
                ui, "demo_editor", static_cast<code_editor::WhitespaceMode>(i));
            ui.request_repaint();
        });
        buttons.child(std::move(button));
    }
    card.child(std::move(buttons));

    code_editor::CodeEditorProps props;
    props.name = "demo_editor";
    props.value = kSample;
    props.size = 12.0f;
    props.syntax = "cpp";
    props.whitespace = static_cast<code_editor::WhitespaceMode>(mode);
    props.radius = 8.0f; // the host below is rounded(8) too
    props.radius_tl = 0.0f; // sits under the card header: square top corners
    props.radius_tr = 0.0f;
    Element host = div().w(pct(100.0f)).h(px(196.0f)).rounded(8.0f).clip()
                       .border(1.0f, t.border);
    host.child(code_editor::build(ui, props));
    card.child(std::move(host));
    return card;
}

} // namespace text_example