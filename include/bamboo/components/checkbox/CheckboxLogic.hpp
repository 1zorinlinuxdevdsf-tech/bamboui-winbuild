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
#include <bamboo/components/checkbox/CheckboxTypes.hpp>

#include <string_view>

namespace bamboo::checkbox::logic {

// Fills in derived values: a positive size, a tick side proportional to the box
// and a radius that never exceeds half the box.
CheckboxProps resolve(CheckboxProps props);

// The tick used when `check` is empty. A stroked polyline, so it renders with
// any tint and scales with the box.
std::string_view default_check_svg();

} // namespace bamboo::checkbox::logic
