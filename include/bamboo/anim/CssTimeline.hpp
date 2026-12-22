#pragma once
#include <bamboo/anim/CssAnimation.hpp>
#include <bamboo/core/frame.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// Parses animation-timeline declarations:
//   scroll() / scroll(nearest|root|self [block|inline])
//   view([block|inline]) / auto
std::optional<TimelineSpec> parse_animation_timeline(
    std::string_view text, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);
[[nodiscard]] std::string timeline_to_css(const TimelineSpec& timeline);

// Parses animation-range into normalized 0..1 fractions along the timeline.
// Supports percentage ranges ("entry 10% exit 90%") and the basic named
// keywords cover/contain/entry/exit (mapped to fractions, documented in the
// guide as an approximation of the full named-range model).
std::optional<std::pair<float, float>> parse_animation_range(
    std::string_view text, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

// Resolves timeline progress for node `id` from the Frame's scroll state and
// rects. Returns false when the timeline is time-based or the node has no
// usable scroll container (progress left unchanged).
bool resolve_css_timeline_progress(const Frame& frame, NodeId id,
                                   const TimelineSpec& timeline, float range_start,
                                   float range_end, float* progress);

// JSON bridge used by parse_clip: parses an animation.timeline object or
// string value into TimelineSpec.
std::optional<TimelineSpec> parse_timeline_json(
    std::string_view json_token, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

} // namespace bamboo::anim
