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

#include "syntax.hpp"

#include <algorithm>

namespace bamboo::terminal::syntax {

Props from_props(const bamboo::Props& props) {
    Props out;
    out.name = props.string("name", out.name);
    out.shell = props.string("shell", out.shell);
    out.command = props.string("command", out.command);
    out.cwd = props.string("cwd", out.cwd);
    out.font_family = props.string("font_family", out.font_family);
    out.font_size = static_cast<float>(props.number("font_size", out.font_size));
    out.line_height = static_cast<float>(props.number("line_height", out.line_height));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.cols = static_cast<int>(props.number("cols", out.cols));
    out.rows = static_cast<int>(props.number("rows", out.rows));
    out.scrollback = static_cast<int>(props.number("scrollback", out.scrollback));
    out.copy_on_select = props.boolean("copy_on_select", out.copy_on_select);
    out.mouse = props.boolean("mouse", out.mouse);
    out.ime_enabled = props.boolean("ime_enabled", out.ime_enabled);
    out.keyboard = props.boolean("keyboard", out.keyboard);
    out.pointer = props.boolean("pointer", out.pointer);
    out.clicks = props.boolean("clicks", out.clicks);
    out.motion = props.boolean("motion", out.motion);
    out.scroll = props.boolean("scroll", out.scroll);
    out.selection = props.boolean("selection", out.selection);

    const std::string cursor = props.string("cursor", "block");
    if (cursor == "bar") out.cursor = CursorStyle::Bar;
    else if (cursor == "underline") out.cursor = CursorStyle::Underline;
    else out.cursor = CursorStyle::Block;

    out.font_size = std::max(1.0f, out.font_size);
    out.line_height = std::max(0.5f, out.line_height);
    out.padding = std::max(0.0f, out.padding);
    out.radius = std::max(0.0f, out.radius);
    out.cols = std::max(0, out.cols);
    out.rows = std::max(0, out.rows);
    out.scrollback = std::max(0, out.scrollback);
    return out;
}

} // namespace bamboo::terminal::syntax
