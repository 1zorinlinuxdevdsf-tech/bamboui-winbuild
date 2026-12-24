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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
namespace {
using namespace bamboo;
Element build_spotlight_card(Ui& ui, const Props& p) {
    spotlightcard::SpotlightCardProps props;
    props.width = float(p.number("width", props.width));
    props.height = float(p.number("height", props.height));
    props.radius = float(p.number("radius", props.radius));
    props.padding = float(p.number("padding", props.padding));
    props.spotlight_color = p.string("spotlight_color", props.spotlight_color);
    props.intensity = float(p.number("intensity", props.intensity));
    props.spotlight_size = float(p.number("spotlight_size", props.spotlight_size));
    props.softness = float(p.number("softness", props.softness));
    props.shape = p.string("shape", props.shape);
    props.border_glow = float(p.number("border_glow", props.border_glow));
    props.proximity = float(p.number("proximity", props.proximity));
    props.smoothing = float(p.number("smoothing", props.smoothing));
    props.ambient = p.boolean("ambient", props.ambient);
    props.flare = p.boolean("flare", props.flare);
    props.grain = float(p.number("grain", props.grain));
    props.theme = p.string("theme", props.theme);
    props.title = p.string("title", props.title);
    props.subtitle = p.string("subtitle", props.subtitle);
    props.title_color = p.string("title_color", props.title_color);
    props.subtitle_color = p.string("subtitle_color", props.subtitle_color);
    props.surface = p.string("surface", props.surface);
    props.border_color = p.string("border_color", props.border_color);
    props.title_size = float(p.number("title_size", props.title_size));
    props.subtitle_size = float(p.number("subtitle_size", props.subtitle_size));
    props.paused = p.boolean("paused", props.paused);
    return spotlightcard::build(props, &ui);
}
}
BAMBOO_COMPONENT_ENTRY(spotlight_card, build_spotlight_card)
