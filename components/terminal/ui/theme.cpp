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

#include <bamboo/components/terminal/TerminalTypes.hpp>

namespace bamboo::terminal {

Palette Palette::from_theme(const Theme& theme) {
    Palette palette;
    // Theme ANSI palette (SEF `ansi` / ansi.json). A theme that leaves every
    // slot transparent keeps the standard dark palette so contrast never breaks.
    bool has_ansi = false;
    for (const Color c : theme.terminal_ansi) {
        if (c.a > 0) {
            has_ansi = true;
            break;
        }
    }
    if (has_ansi) {
        palette.ansi = theme.terminal_ansi;
    } else {
        palette.ansi = {rgb(0x1B1B1F), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                        rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xD7DAE0),
                        rgb(0x5C6370), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                        rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xFFFFFF)};
    }
    palette.fg = theme.fg;
    palette.bg = theme.bg;
    palette.cursor = theme.primary.visible() ? theme.primary : theme.fg;
    palette.selection = with_alpha(theme.primary.visible() ? theme.primary : theme.fg, 0.30f);
    return palette;
}

} // namespace bamboo::terminal
