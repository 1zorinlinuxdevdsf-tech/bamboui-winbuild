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

namespace bamboo::tooltip {

// A small floating label. Position is supplied by tooltip::show (or by the
// caller with Element::absolute); this struct owns only content and paint.
struct TooltipProps {
    std::string value{"Tooltip"};
    float size = 13.0f;
    std::string weight{"regular"};
    // Smaller type and padding; radius and colors remain fully configurable.
    bool compact = false;
    // Seconds the pointer must stay over the target before the tooltip opens.
    float delay = 0.4f;

    // 0 means intrinsic size. Width is the outer box, padding included.
    float width = 0.0f;
    float height = 0.0f;
    float padding_x = 10.0f;
    float padding_y = 6.0f;

    std::string background{}; // empty = theme.surface_alt
    std::string text_color{}; // empty = theme.fg

    bool border = true;
    float border_width = 1.0f;
    std::string border_color{}; // empty = theme.border

    // Uniform radius; 0 means square.
    float radius = 8.0f;
    // Per-corner overrides. -1 means "use radius".
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    // A floating label is exactly what a shadow is for.
    shadow::ShadowProps shadow{};
};

} // namespace bamboo::tooltip
