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

#include <bamboo/components/input/InputApi.hpp>

#include <bamboo/components/input/InputSyntax.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

#include <string>

#include "../logic/InputLogic.hpp"

namespace bamboo::field {

Element build(const InputProps& props) {
    const InputProps values = logic::resolve(props);
    const bool placeholder = values.value.empty();

    // Surface root + scroll viewport + editable text. The viewport is the real
    // scroll component, so horizontal overflow follows the caret and vertical
    // overflow gets the same scrollbars and styling as every other viewport.
    Element root = div();
    Element editor = text(placeholder ? values.placeholder : values.value);
    syntax::apply(root, editor, values);
    editor.editable();
    editor.ime_enabled(values.ime_enabled);
    if (placeholder) editor.text_placeholder(true);
    const std::string key = values.name.empty()
                                ? "input_" + std::to_string(root.id())
                                : values.name;
    editor.key(key);

    bamboo::scroll::ScrollProps scroll = values.scroll;
    if (scroll.key.empty()) scroll.key = key + "::scroll";
    scroll.viewport_width = 0.0f;
    scroll.viewport_height = 0.0f;
    scroll.padding = 0.0f;
    scroll.gap = 0.0f;
    Element viewport = bamboo::scroll::build(scroll);
    viewport.grow(1.0f).full_width().items_start().clip();
    // Keep the scrollport pinned to the field height so overflowing content
    // scrolls instead of stretching the field.
    if (values.height > 0.0f) viewport.h(pct(100.0f));
    viewport.child(editor);
    root.child(viewport);

    return root;
}

} // namespace bamboo::field
