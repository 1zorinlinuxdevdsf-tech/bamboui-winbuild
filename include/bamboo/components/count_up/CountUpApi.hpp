#pragma once
#include <bamboo/components/count_up/CountUpTypes.hpp>
#include <bamboo/anim/Timing.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>

#include <memory>
#include <string>

namespace bamboo {
class Ui;
}
namespace bamboo::countup {

// Pure, deterministic text/value formatting and easing helpers.
std::string format_count(double value, const CountUpProps& props);
anim::TimingFunction resolve_easing(std::string_view text);
double sample_count(const CountUpProps& props, float progress);

struct CountUpState {
    Signal<double> value{0.0};
    double from = 0.0;
    double to = 0.0;
    float duration = 1.0f;
    float delay = 0.0f;
    anim::TimingFunction easing = anim::TimingFunction::linear();
    bool started = false;
    bool finished = false;
    bool timer_pending = false;
    double start_time = 0.0;

    void reset(const CountUpProps& props);
    // Advances from `elapsed` seconds using the easing; returns true when done.
    bool advance_seconds(double elapsed, const CountUpProps& props);
};

// Port of React Bits CountUp (https://reactbits.dev/text-animations/count-up).
// MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.
Element build(const CountUpProps& props, Ui* ui = nullptr);
Element build(const CountUpProps& props, Ui& ui);

} // namespace bamboo::countup
