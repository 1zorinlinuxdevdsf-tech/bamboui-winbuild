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
#include <bamboo/components/count_up/CountUpTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>
#include <memory>
#include <string>

namespace bamboo {
class Ui;
}
namespace bamboo::countup {

// Exact React Bits helpers: decimal place detection, compact unit scaling
// (thresholds * 0.9995), grouping, padding and easing.
int decimal_places(double value);
std::string format_count(double value, const CountUpProps& props);
double ease_count(std::string_view easing, double t);
double sample_count(const CountUpProps& props, float progress);

struct CountUpState {
    Signal<double> value{0.0};
    double from = 0.0;
    double to = 0.0;
    float duration = 2.0f;
    float delay = 0.0f;
    std::string easing = "easeOut";
    bool started = false;
    bool finished = false;
    bool timer_pending = false;
    double start_time = 0.0;
    bool auto_started = false;
    bool end_fired = false;

    void reset(const CountUpProps& props);
    // Advances from `elapsed` seconds using the exact easing; returns true
    // when the animation is complete.
    bool advance_seconds(double elapsed, const CountUpProps& props);
};

// Port of React Bits CountUp. `ui` drives the 60 Hz timer; headless builds
// show the initial/start value unless `value >= 0`.
Element build(const CountUpProps& props, Ui* ui = nullptr);
Element build(const CountUpProps& props, Ui& ui);

} // namespace bamboo::countup
