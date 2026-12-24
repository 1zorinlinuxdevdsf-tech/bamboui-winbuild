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
#include <bamboo/components/shadow/ShadowProps.hpp>

#include <string>

namespace bamboo::button {

// Data accepted by the button component. Colors are strings so the manifest
// stays renderer-agnostic; empty means "use the theme".
struct ButtonProps {
    std::string value{"Button"};
    float size = 15.0f;
    std::string weight{"semibold"};
    // Line-height multiplier. Centering uses it, so a styled line height must
    // reach the component before it computes its padding.
    float leading = 1.2f;

    // Legacy numeric width. > 0 is a fixed px width; <= 0 is the deprecated
    // compatibility path that leaves the button auto-sized to label + padding.
    // New code sets fit_content = true (or an explicit width).
    float width = 0.0f;
    // Explicit shrink-to-content width (Length::Fit); wins over width.
    bool fit_content = false;
    float height = 40.0f;
    float padding_x = 16.0f;
    // Per-side overrides for asymmetric content, like a row whose icon sits on
    // one edge. Negative means "use padding_x".
    float padding_left = -1.0f;
    float padding_right = -1.0f;

    // Compact buttons keep the label typography untouched and reduce only the
    // chrome: height is capped at 28 px and horizontal padding at 10 px.
    // With height == 0 the natural height uses 4 px vertical padding.
    bool compact = false;

    // < 0 (the default) asks the theme for radius_md; 0 is square.
    float radius = -1.0f;

    bool border = true;
    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};
    std::string text_color{};

    // center (default), left, right, top, bottom.
    std::string align{"center"};

    // Visual nudge of the label inside the button, in logical px.
    float text_x = 0.0f;
    float text_y = 0.0f;

    bool hover = true;
    std::string hover_background{};
    std::string hover_border_color{};
    std::string hover_text_color{};

    // The button's shadow derives from its own box and radius.
    shadow::ShadowProps shadow{};
};

} // namespace bamboo::button
