#pragma once
#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/Timing.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// One entry of transition-property / duration / timing / delay (plus the
// shorthand). The keyword "all" expands to every animatable paint property.
struct TransitionSpec {
    CssProperty property = CssProperty::Opacity;
    bool all = false;
    double duration_ms = 0.0;
    double delay_ms = 0.0;
    TimingFunction timing = TimingFunction::ease();
};

struct TransitionList {
    std::vector<TransitionSpec> specs;
};

// Parses the transition shorthand list (comma separated):
//   transition: opacity 200ms ease, transform 300ms cubic-bezier(0.2, 0, 0, 1) 50ms
std::optional<TransitionList> parse_transition_shorthand(
    std::string_view css, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

// Accepts either the shorthand or longhand declarations
// (transition-property/-duration/-timing-function/-delay) with comma lists.
std::optional<TransitionList> parse_transition_css(
    std::string_view css, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

[[nodiscard]] std::vector<CssProperty> transition_animatable_properties();
[[nodiscard]] const TransitionSpec* find_transition_spec(const TransitionList& list,
                                                         CssProperty property);
[[nodiscard]] double transition_total_ms(const TransitionList& list);
// Eased progress at elapsed wall time (ms) since the transition started.
[[nodiscard]] float transition_eased_progress(const TransitionSpec& spec, double elapsed_ms);

// Blends from -> to per transition spec at elapsed_ms. Properties without a
// matching spec jump to their target value (CSS default snap). done is set
// true once every transition has passed delay + duration.
[[nodiscard]] Style blend_transition_style(const Style& from, const Style& to,
                                           const TransitionList& transitions,
                                           double elapsed_ms, bool* done = nullptr);

} // namespace bamboo::anim
