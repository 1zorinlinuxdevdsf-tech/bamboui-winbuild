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
#include <string>
#include <string_view>

namespace bamboo::icon {

// A compile-time icon handle. Generated package headers create these, e.g.
// `inline constexpr Icon house{"proicons:house", "node_modules/.../house.js"};`.
// `path` is optional and lets generated handles read just their own asset
// instead of scanning every installed icon package at startup.
struct Icon {
    std::string_view name{};
    std::string_view path{};
};

// A monochrome SVG icon. `name` resolves through icons::IconPack; a raw SVG
// string is also accepted, so packages can pass their own asset inline.
struct IconProps {
    std::string name{"home"};
    float size = 20.0f;
    std::string color{}; // empty = theme.fg
    std::string path{};  // optional direct SVG/JS asset; skips package lookup
};

} // namespace bamboo::icon
