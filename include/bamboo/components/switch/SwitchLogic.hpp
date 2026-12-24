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
#include <bamboo/components/switch/SwitchTypes.hpp>

namespace bamboo::toggle::logic {

// Fills in derived values: track and thumb sides that fit the props, an
// automatic radius (pill track, circular thumb) and a content side proportional
// to the thumb.
SwitchProps resolve(SwitchProps props);

// Thumb offset inside the track, in the track's local coordinates. `t` is the
// eased travel, 0 for off and 1 for on, so an animation only interpolates.
float thumb_x(const SwitchProps& props, float t);
float thumb_x(const SwitchProps& props);
float thumb_y(const SwitchProps& props);

} // namespace bamboo::toggle::logic
