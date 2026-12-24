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
#include <bamboo/components/aurora/AuroraApi.hpp>
namespace {
using namespace bamboo;
using namespace bamboo::aurora::contract;
aurora::AuroraProps to_props(const Props& p) {
    aurora::AuroraProps out;
    out.width = float(p.number(kWidth, out.width));
    out.height = float(p.number(kHeight, out.height));
    out.radius = float(p.number(kRadius, out.radius));
    out.opacity = float(p.number(kOpacity, out.opacity));
    out.color_stops[0] = p.string(kStop1, out.color_stops[0]);
    out.color_stops[1] = p.string(kStop2, out.color_stops[1]);
    out.color_stops[2] = p.string(kStop3, out.color_stops[2]);
    out.color_stops[3] = p.string(kStop4, out.color_stops[3]);
    out.color_stops[4] = p.string(kStop5, out.color_stops[4]);
    out.stop_count = int(p.number(kStopCount, out.stop_count));
    out.amplitude = float(p.number(kAmplitude, out.amplitude));
    out.blend = float(p.number(kBlend, out.blend));
    out.speed = float(p.number(kSpeed, out.speed));
    out.wave_height = float(p.number(kWaveHeight, out.wave_height));
    out.scale = float(p.number(kScale, out.scale));
    out.glow = float(p.number(kGlow, out.glow));
    out.brightness = float(p.number(kBrightness, out.brightness));
    out.layers = int(p.number("layers", out.layers));
    out.direction = p.string(kDirection, out.direction);
    out.mouse_interaction = p.boolean(kMouseInteraction, out.mouse_interaction);
    out.intro = p.boolean(kIntro, out.intro);
    out.light_mode = p.boolean(kLightMode, out.light_mode);
    out.paused = p.boolean(kPaused, out.paused);
    out.paint_hz = float(p.number(kPaintHz, out.paint_hz));
    out.color_a = p.string(kLegacyColorA, out.color_a);
    out.color_b = p.string(kLegacyColorB, out.color_b);
    out.color_c = p.string(kLegacyColorC, out.color_c);
    out.intensity = float(p.number(kLegacyIntensity, out.intensity));
    return out;
}
Element build_aurora(Ui&, const Props& p) { return aurora::build(to_props(p)); }
}
BAMBOO_COMPONENT_ENTRY(aurora, build_aurora)
