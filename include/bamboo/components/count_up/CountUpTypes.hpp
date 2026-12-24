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
// Port 1:1 de React Bits CountUp (https://reactbits.dev/text-animations/count-up).
// Fuente: src/content/TextAnimations/CountUp/CountUp.jsx — MIT + Commons
// Clause License Condition v1.0, Copyright (c) 2026 David Haz.
#include <functional>
#include <string>

namespace bamboo::countup {

struct CountUpProps {
    // Stable identity for the live timer (BamboUI extension).
    std::string name = "count_up";
    // React Bits CountUp props (same names/defaults, snake_case).
    double from = 0.0;
    double to = 1000.0; // React Bits requires `to`; BamboUI demo default 1000
    std::string direction = "up"; // up | down
    float delay = 0.0f;
    float duration = 2.0f;
    bool start_when = true;
    std::string separator = "";
    std::string prefix = "";
    std::string suffix = "";
    std::string mode = "count"; // count | roll (roll falls back to count)
    std::string easing = "easeOut"; // linear | easeOut | expo | spring (+ CSS names)
    int decimals = -1; // -1 = automatic (React Bits decimals undefined)
    std::string format = "standard"; // standard | compact
    std::string trigger = "view"; // view | load
    bool replay_on_hover = false;
    // BamboUI extensions.
    double value = -1.0; // >= 0 renders this fixed value
    float size = 28.0f;
    bool bold = true;
    std::string color = "";
    bool auto_play = true;
    std::function<void()> on_start = nullptr; // JS onStart callback (typed API)
    std::function<void()> on_end = nullptr;   // JS onEnd callback (typed API)
};

} // namespace bamboo::countup
