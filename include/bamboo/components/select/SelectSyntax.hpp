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
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/components/select/SelectTypes.hpp>
#include <bamboo/ui/color.hpp>

#include <string_view>

namespace bamboo::select::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// The trigger is a button, so it keeps the button's hover paint and outline.
button::ButtonProps trigger_button(const SelectProps& props);

} // namespace bamboo::select::syntax
