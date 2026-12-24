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

#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <algorithm>
#include <string>

namespace bamboo::aurora::logic {
using namespace bamboo::aurora::contract;

shadersurface::ShaderSurfaceProps to_surface_props(const AuroraProps& props) {
    shadersurface::ShaderSurfaceProps out;
    out.preset = std::string(kSurfacePreset);
    out.width = std::max(0.0f, props.width);
    out.height = std::max(0.0f, props.height);
    out.radius = std::max(0.0f, props.radius);
    out.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    out.paint_hz = props.paint_hz;
    out.paused = props.paused;

    // Legacy aliases take precedence only when explicitly set (non-empty /
    // >= 0); the canonical props remain the React Bits names.
    std::array<std::string, 5> stops = props.color_stops;
    if (!props.color_a.empty()) stops[0] = props.color_a;
    if (!props.color_b.empty()) stops[1] = props.color_b;
    if (!props.color_c.empty()) stops[2] = props.color_c;
    static constexpr const char* kKeys[5] = {"color_stop_1", "color_stop_2", "color_stop_3",
                                             "color_stop_4", "color_stop_5"};
    for (int i = 0; i < 5; ++i) {
        if (!stops[size_t(i)].empty()) out.colors[kKeys[i]] = stops[size_t(i)];
    }
    const float brightness = props.intensity >= 0.0f ? props.intensity : props.brightness;
    out.numbers[std::string(kAmplitude)] = double(props.amplitude);
    out.numbers[std::string(kBlend)] = double(props.blend);
    out.numbers[std::string(kSpeed)] = double(props.speed);
    out.numbers[std::string(kWaveHeight)] = double(props.wave_height);
    out.numbers[std::string(kScale)] = double(props.scale);
    out.numbers[std::string(kGlow)] = double(props.glow);
    out.numbers[std::string(kBrightness)] = double(brightness);
    out.numbers[std::string(kLayers)] = double(props.layers);
    out.numbers[std::string(kStopCount)] = double(props.stop_count);
    out.numbers["flip"] = props.direction == "bottom" ? 1.0 : 0.0;
    out.numbers["light_mode"] = props.light_mode ? 1.0 : 0.0;
    out.numbers[std::string(kIntro)] = props.intro ? 1.0 : 0.0;
    out.numbers[std::string(kMouseInteraction)] = props.mouse_interaction ? 1.0 : 0.0;
    return out;
}
} // namespace bamboo::aurora::logic
