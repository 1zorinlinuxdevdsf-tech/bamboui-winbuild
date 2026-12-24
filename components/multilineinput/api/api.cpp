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

#include <bamboo/components/multilineinput/MultiLineInputApi.hpp>

#include <bamboo/components/multilineinput/MultiLineInputSyntax.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

#include <string>

#include "../logic/MultilineInputLogic.hpp"

namespace bamboo::multilineinput {

Element build(const MultilineInputProps& props) {
    const MultilineInputProps values = logic::resolve(props);

    Element root = div().flex_col().shrink(0.0f);
    const std::string key = values.name.empty()
                                ? "multilineinput_" + std::to_string(root.id())
                                : values.name;
    const bool placeholder = values.value.empty();

    Element editor = text(placeholder ? values.placeholder : values.value);
    Element grip = div();
    syntax::apply(root, editor, grip, values);

    if (!values.disabled) editor.editable();
    editor.ime_enabled(values.ime_enabled);
    editor.multiline();
    if (placeholder) editor.text_placeholder();
    editor.key(key + "::text");

    // Use the exact viewport built by the scroll component, including its
    // visible/auto scrollbar, hover state and option parsing. Only the field's
    // own dimensions drive this viewport; the scroll component's optional
    // viewport sizing is not part of the multiline input surface.
    bamboo::scroll::ScrollProps scroll = values.scroll;
    scroll.key = key + "::scroll";
    scroll.viewport_width = 0.0f;
    scroll.viewport_height = 0.0f;
    scroll.padding = 0.0f;
    scroll.gap = 0.0f;
    Element viewport = bamboo::scroll::build(scroll);
    viewport.grow(1.0f).full_width();
    // The layout's flex pass grows but does not shrink. A percentage height
    // pins the scrollport to the field height instead of letting the full text
    // height push it past the surface.
    if (values.height > 0.0f) viewport.h(pct(100.0f));
    viewport.child(editor);
    root.child(viewport);

    root.resize_key(key + "::resize")
        .resizable(!values.disabled)
        .resize_limits(values.min_width, values.min_height);

    if (!values.disabled) {
        grip.resize_grip();
        root.child(grip);
    }

    return root;
}

} // namespace bamboo::multilineinput
