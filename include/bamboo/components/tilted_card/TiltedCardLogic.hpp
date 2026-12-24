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
#include <bamboo/components/tilted_card/TiltedCardTypes.hpp>
#include <bamboo/ui/style.hpp>
namespace bamboo::tiltedcard::logic {
// JS `step(state, key, target, omega, zeta, dt)`: 240 Hz substeps, snap when
// |target-value| < 0.001 and |velocity| < 0.01. Returns true if still moving.
bool spring_step(float& value, float& velocity, float target, float omega, float zeta, float dt);
float smoother(float t);
void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_shadow_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_caption_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
}
