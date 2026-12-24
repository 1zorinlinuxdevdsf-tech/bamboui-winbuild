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

#include <cstdlib>
#include <string>

using namespace bamboo;

namespace {

Element sample(Ui& ui, const std::string& family, const std::string& value, float size,
               FontWeight weight) {
    Element node = text(value);
    node.text_size(size)
        .font_weight(weight)
        .font_family(family)
        .text_wrap(TextWrap::NoWrap)
        .text_selectable(false);
    (void)ui;
    return node;
}

} // namespace

Element bamboo_app_view(Ui& ui) {
    const char* family_env = std::getenv("FONT_FAMILY");
    const std::string family = family_env ? family_env : "";

    const Theme& t = ui.theme();
    Element root = div().flex_col().size_full().gap(14.0f).p(28.0f).bg(t.bg);

    Element header = text(family.empty() ? "? " + std::string("(sin FONT_FAMILY)") : family);
    header.text_size(30.0f).font_weight(FontWeight::SemiBold).text_selectable(false);
    if (!family.empty()) header.font_family(family);
    root.child(header);

    const std::string alphabet = "AaBbCcDdEeFfGgHhIiJjKk scale 0123456789";
    root.child(sample(ui, family, alphabet + " — Regular 400", 30.0f, FontWeight::Regular));
    root.child(sample(ui, family, alphabet + " — Medium 500", 30.0f, FontWeight::Medium));
    root.child(sample(ui, family, alphabet + " — SemiBold 600", 30.0f, FontWeight::SemiBold));
    root.child(sample(ui, family, alphabet + " — Bold 700", 30.0f, FontWeight::Bold));
    root.child(sample(ui, family, "smaller text 0123456789 abcdefghij", 16.0f,
                      FontWeight::Regular));

    Element emoji = text("\xF0\x9F\x98\x80 \xF0\x9F\x8E\x89 \xE2\x9D\xA4\xEF\xB8\x8F "
                         "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D"
                         "\xF0\x9F\x91\xA7 \xF0\x9F\x87\xAA\xF0\x9F\x87\xB8 \xE2\x98\x80\xEF\xB8\x8F "
                         "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD fin");
    emoji.text_size(42.0f).text_wrap(TextWrap::NoWrap).text_selectable(false);
    if (!family.empty()) emoji.font_family(family);
    root.child(emoji);

    Element mixed = text("Hola \xF0\x9F\x98\x80 mundo \xE2\x9D\xA4\xEF\xB8\x8F fin 0123");
    mixed.text_size(24.0f).font_weight(FontWeight::SemiBold).text_wrap(TextWrap::NoWrap)
        .text_selectable(false);
    if (!family.empty()) mixed.font_family(family);
    root.child(mixed);

    return root;
}
