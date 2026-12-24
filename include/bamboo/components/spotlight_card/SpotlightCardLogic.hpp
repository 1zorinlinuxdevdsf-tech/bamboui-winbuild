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
#include <bamboo/components/spotlight_card/SpotlightCardTypes.hpp>
#include <bamboo/ui/paint.hpp>
namespace bamboo::spotlightcard::logic {
// Exact React Bits falloff(): core = (1-softness)^1.5 * 0.85, then
// smooth + (glow - smooth) * softness where g=(t-core)/(1-core).
float falloff_alpha(float t, float softness);
// Builds the radial light gradient (circle or beam) with 4 sampled stops from
// the original 16-stop falloff curve (renderer gradient limit).
Gradient light_gradient(float px, float py, float width, float height, float size,
                        float softness, float intensity, Color color, float presence,
                        bool beam, float flare);
Gradient edge_gradient(float px, float py, float width, float height, float size,
                       Color color, float presence, float border_glow, float flare, bool beam);
}
