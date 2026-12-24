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
#include <bamboo/anim/CssAnimation.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// One animated value over the clip's normalized time. Frames are stored already
// eased and evenly spaced at the clip's tick rate, so playing a clip is a lerp
// between two neighbours and never a curve evaluation.
struct Channel {
    std::string name;
    std::vector<float> frames;

    [[nodiscard]] float sample(float u) const;
};

// A clip is data: what moves, for how long and with which curve. The runtime
// owns no timing of its own, so retuning an animation is editing a .anim.json.
//
// Two authoring forms land in the same runtime shape:
//   - "channels": dense frames per channel, what an exporter bakes;
//   - "keys": sparse values with an easing name, baked at load into frames.
struct Clip {
    std::string id;      // "<scope>/<role>/<name>", e.g. "switch/state/thumb"
    std::string scope;   // "global" or a component id
    std::string target;  // "*" for everyone, otherwise the owning component id
    std::string role;    // state, feedback, enter, exit, transition, loop
    std::string trigger; // hover, press, click, toggle, loop, enter, exit, state, manual
    std::string description; // human note from the JSON, shown by galleries
    std::string inspiration; // optional source note/link from the JSON
    std::string source;  // file or "embedded", for logs
    int tick_rate = 60;  // frames per second in the stored table
    // Optional playback cadence for paint-only looping motion (0 = continuous
    // sampling every frame). Used by stress scenes whose backdrop animation
    // intentionally updates at 30 Hz instead of every display refresh.
    float paint_hz = 0.0f;
    // Authoring capability, not a playback decision: a clip may loop only when
    // the code that plays it also asks for a loop.
    bool loop = false;
    // Direct clips publish their channels as absolute values over the clip
    // phase (enter/exit/loops/click pulses). Progress clips (default) treat
    // offset_x/offset_y/scale as final values multiplied by the eased "t"
    // progress, which is what hover/press/lift toggles need.
    bool direct = false;
    float duration = 0.0f; // seconds; "duration_ms" or derived from the frames
    std::vector<Channel> channels;
    // Schema v2: CSS keyframes + timing spec. Null for legacy v1 clips.
    std::shared_ptr<const CssAnimationData> css;

    [[nodiscard]] bool is_css() const { return static_cast<bool>(css); }
    [[nodiscard]] bool valid() const {
        return !id.empty() && (duration > 0.0f || (css && css->valid()));
    }

    // Runtime gate: a clip owned by one component may only play for that
    // component, and a clip targeted at one component may only play there.
    [[nodiscard]] bool allows(std::string_view component) const {
        const bool scope_ok = scope == "global" || scope == component;
        const bool target_ok = target == "*" || target == component;
        return scope_ok && target_ok;
    }

    [[nodiscard]] const Channel* channel(std::string_view name) const {
        for (const Channel& channel : channels) {
            if (channel.name == name) return &channel;
        }
        return nullptr;
    }

    [[nodiscard]] float sample(std::string_view name, float u, float fallback = 0.0f) const {
        const Channel* found = channel(name);
        return found ? found->sample(u) : fallback;
    }

    // The curve the clip declares in "t", or the identity. Everything a
    // component does with a state clip is a function of this value.
    [[nodiscard]] float eased(float u) const {
        const Channel* curve = channel("t");
        return curve ? curve->sample(u) : (u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u));
    }

    // True when the clip animates the paint transform channels the core's
    // motion path knows (offset_x/offset_y/scale/opacity).
    [[nodiscard]] bool paints_motion() const {
        if (css) {
            for (const CssProperty property : css->properties()) {
                if (css_property_paints(property)) return true;
            }
        }
        for (const Channel& c : channels) {
            if (c.name == "offset_x" || c.name == "offset_y" ||
                c.name == "scale" || c.name == "opacity") {
                return true;
            }
        }
        return false;
    }
};

// Parses one clip document. Returns std::nullopt and fills `error` on malformed
// input: a missing id, an id without a scope, empty frames or no timing at all.
std::optional<Clip> parse_clip(std::string_view json, std::string* error = nullptr);

} // namespace bamboo::anim
