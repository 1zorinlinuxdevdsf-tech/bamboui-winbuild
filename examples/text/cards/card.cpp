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

// Shared chrome for every card in this window. It lives in its own file so a
// card edit does not drag the shared look through the compiler.

#include "cards.hpp"

using namespace bamboo;

namespace text_example {

Element card_surface(const Theme& theme) {
    return div()
        .flex_col()
        .gap(10.0f)
        .w(px(kCardWidth))
        .p(12.0f)
        .bg(theme.surface)
        .rounded(12.0f);
}

Element caption(Ui& ui, const Theme& theme, const char* value) {
    Element node = ui.components().create(
        "text", ui, Props{}.set("value", value).set("size", 11.0));
    node.text_color(theme.fg_muted);
    return node;
}

} // namespace text_example
