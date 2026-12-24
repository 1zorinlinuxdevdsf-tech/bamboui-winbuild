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

// Terminal card: a real shell on a POSIX PTY, parsed by libvterm and painted
// with the normal text renderer in cell mode. Click to focus, type, use
// Ctrl+Shift+C/V for copy/paste, Shift+PageUp/Down for the scrollback.

#include "cards.hpp"

#include <bamboo/components/terminal/TerminalApi.hpp>
#include <bamboo/ui/cursor.hpp>

using namespace bamboo;

namespace text_example {

Element terminal_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Terminal · PTY + libvterm sobre el text renderer"));

    Element hint =
        text("Click para enfocar. Ctrl+Shift+C/V copiar y pegar; "
             "Shift+PageUp/Down recorre el scrollback.");
    hint.text_size(11.0f).text_color(t.fg_muted).leading(1.45f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    card.child(std::move(hint));

    terminal::Props props;
    props.name = "text_example_terminal";
    props.font_family = "monospace";
    props.font_size = 12.0f;
    props.line_height = 1.25f;
    props.padding = 8.0f;
    props.scrollback = 2000;
    props.copy_on_select = true;

    // The host is the rounded/clipped window; the terminal grid derives its
    // cols/rows from this box on the first laid-out frame.
    Element host = div().w(pct(100.0f)).h(px(300.0f)).rounded(8.0f).clip()
                       .border(1.0f, t.border).bg(t.bg);
    host.child(terminal::build(ui, props));
    card.child(std::move(host));
    return card;
}

} // namespace text_example
