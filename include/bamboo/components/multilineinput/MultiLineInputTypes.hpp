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

#pragma once
#include <bamboo/components/scroll/ScrollTypes.hpp>
#include <string>

namespace bamboo::multilineinput {

// Multiline variant of the input component. It accepts the same styling and
// editing props as `input`, plus the shared scroll options and a built-in
// bottom-right resize grip.
struct MultilineInputProps {
    std::string name{}; // stable edit key; empty falls back to the node id
    std::string value{};
    std::string placeholder{"Escribe un mensaje…"};
    float size = 15.0f;
    std::string weight{"regular"};

    float width = 0.0f; // 0 = use the flow width (stretch in a column)
    float height = 120.0f;
    float min_width = 160.0f;
    float min_height = 88.0f;
    float padding_x = 12.0f;

    // Reuse the exact viewport configuration exposed by the scroll component.
    bamboo::scroll::ScrollProps scroll{};

    // < 0 asks the theme for its default radius; 0 removes rounding.
    float radius = -1.0f;
    // Stroke thickness. border is the legacy name; border_width wins when set
    // (>= 0), so existing callers that only use border keep working.
    float border = 1.0f;
    float border_width = -1.0f;
    std::string border_color{};
    std::string background{};
    std::string text_color{};
    std::string placeholder_color{};

    bool focused = false;
    bool disabled = false;

    // Per-field system shortcut policy. The global bamboo::shortcuts layer can
    // still disable a binding for the whole app.
    bool enable_select_all = true;
    bool enable_copy = true;
    bool enable_cut = true;
    bool enable_paste = true;
    bool ime_enabled = true;
};

} // namespace bamboo::multilineinput
