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
// The cascade: matched rules -> computed styles for one node, with
// inheritance and CSS custom properties. This is the part of the port that
// decides *what* a declaration means; the pipeline only turns the result
// into the IR.

#include <bamboo/port/css.hpp>
#include <bamboo/port/html.hpp>
#include <bamboo/port/ir.hpp>
#include <bamboo/port/registry.hpp>
#include <bamboo/port/report.hpp>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::port {

// Canonical CSS property -> typed value, plus inherited custom properties
// stored as keyword values under their "--name".
using StyleMap = std::map<std::string, Val, std::less<>>;

// How one @media prelude applies to the ported window.
enum class MediaVerdict { Apply, Skip, Unknown };

// The window the page is ported for. Media queries are evaluated against it
// (min-width/max-width and friends), so desktop rules win at desktop sizes
// instead of every breakpoint collapsing into the mobile base.
struct Viewport {
    float width = 1280.0f;
    float height = 800.0f;
};

void set_viewport(float width, float height);
Viewport viewport();

MediaVerdict media_verdict(std::string_view media);

// The page root font size (html / :root font-size), which scales em and rem.
float detect_root_font(const std::vector<Rule>& rules);

// Resolves the cascade, custom properties, inheritance and :hover paint for
// one HTML node. `parent_styles` is the computed style of its parent.
StyleMap resolve_styles(const Node& node, const StyleMap& parent_styles,
                        const std::vector<Rule>& rules, const Registry& registry,
                        Report& report, StyleMap* hover_styles);

} // namespace bamboo::port
