#include <bamboo/anim/CssEffect.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::anim {

namespace {

constexpr double kInf = 1e30;

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

float directed_progress(float p, int iteration, AnimationDirection direction) {
    switch (direction) {
    case AnimationDirection::Normal: return p;
    case AnimationDirection::Reverse: return 1.0f - p;
    case AnimationDirection::Alternate:
        return (iteration % 2 == 0) ? p : 1.0f - p;
    case AnimationDirection::AlternateReverse:
        return (iteration % 2 == 0) ? 1.0f - p : p;
    }
    return p;
}

struct PropertyTrack {
    struct Entry {
        float offset = 0.0f;
        CssValue value{};
        const std::optional<TimingFunction>* timing = nullptr;
    };
};

} // namespace

CssPhase compute_css_phase(const AnimationSpec& spec, double local_time_ms,
                           bool loop_override) {
    const double duration = std::max(0.0, spec.duration_ms);
    const double delay = spec.delay_ms;
    const bool infinite = spec.infinite || loop_override;
    const double iterations = infinite ? kInf : std::max(0.0, spec.iterations);
    const double active_duration = infinite ? kInf : duration * iterations;
    const double active_time = local_time_ms - delay;

    CssPhase out;
    out.active_time_ms = active_time;

    float p = 0.0f;
    int iteration = 0;

    if (active_time < 0.0) {
        // Before phase: backwards fill shows the first keyframe progress.
        out.applies = spec.fill == FillMode::Backwards || spec.fill == FillMode::Both;
        out.active = false;
        out.finished = false;
        p = 0.0f;
        iteration = 0;
    } else if (!infinite && active_time >= active_duration) {
        // After phase: forwards fill holds the final keyframe.
        out.applies = spec.fill == FillMode::Forwards || spec.fill == FillMode::Both;
        out.active = false;
        out.finished = true;
        if (iterations <= 0.0) {
            p = 0.0f;
            iteration = 0;
        } else {
            const double whole = std::floor(iterations);
            if (std::fabs(iterations - whole) < 1e-9) {
                iteration = int(std::max(0.0, whole - 1.0));
                p = 1.0f;
            } else {
                iteration = int(whole);
                p = float(iterations - whole);
            }
        }
    } else {
        out.active = true;
        out.finished = false;
        out.applies = true;
        if (duration <= 0.0) {
            p = 0.0f;
            iteration = 0;
        } else {
            const double done = active_time / duration;
            iteration = int(std::floor(done));
            p = float(done - double(iteration));
            if (p < 0.0f) p = 0.0f;
            if (p >= 1.0f) p = 0.999999f;
        }
    }
    out.progress = clamp01(directed_progress(p, iteration, spec.direction));
    return out;
}

CssPhase compute_css_phase(const CssAnimationData& data, double local_time_ms,
                           bool loop_override) {
    return compute_css_phase(data.spec, local_time_ms, loop_override);
}

std::map<CssProperty, CssValue> sample_css_keyframes(
    const CssAnimationData& data, const AnimationSpec& spec, float directed_progress,
    const std::map<CssProperty, CssValue>& underlying,
    const CssLengthContext* context) {
    std::map<CssProperty, CssValue> out;
    const std::vector<CssProperty> properties = data.properties();
    const float progress = clamp01(directed_progress);

    for (const CssProperty property : properties) {
        std::vector<PropertyTrack::Entry> entries;
        for (const Keyframe& frame : data.keyframes) {
            const auto it = frame.values.find(property);
            if (it == frame.values.end()) continue;
            PropertyTrack::Entry entry;
            entry.offset = frame.offset;
            entry.value = resolve_auto_length(property, it->second, context);
            entry.timing = &frame.timing;
            bool merged = false;
            for (PropertyTrack::Entry& existing : entries) {
                if (std::fabs(existing.offset - entry.offset) < 1e-6f) {
                    existing = entry;
                    merged = true;
                    break;
                }
            }
            if (!merged) entries.push_back(entry);
        }
        std::sort(entries.begin(), entries.end(),
                  [](const PropertyTrack::Entry& a, const PropertyTrack::Entry& b) {
                      return a.offset < b.offset;
                  });
        if (entries.empty()) continue;

        auto underlying_it = underlying.find(property);
        if (underlying_it == underlying.end() && property == CssProperty::BackdropFilter) {
            underlying_it = underlying.find(CssProperty::Filter);
        } else if (underlying_it == underlying.end() && property == CssProperty::Filter) {
            underlying_it = underlying.find(CssProperty::BackdropFilter);
        }
        const CssValue fallback = resolve_auto_length(
            property, underlying_it != underlying.end() ? underlying_it->second
                                                        : read_css_property(Style{}, property),
            context);
        if (entries.front().offset > 1e-6f) {
            PropertyTrack::Entry start;
            start.offset = 0.0f;
            start.value = fallback;
            start.timing = nullptr;
            entries.insert(entries.begin(), start);
        }
        if (entries.back().offset < 1.0f - 1e-6f) {
            PropertyTrack::Entry end;
            end.offset = 1.0f;
            end.value = fallback;
            end.timing = nullptr;
            entries.push_back(end);
        }

        if (progress <= entries.front().offset) {
            out[property] = entries.front().value;
            continue;
        }
        if (progress >= entries.back().offset) {
            out[property] = entries.back().value;
            continue;
        }
        for (size_t i = 0; i + 1 < entries.size(); ++i) {
            const PropertyTrack::Entry& a = entries[i];
            const PropertyTrack::Entry& b = entries[i + 1];
            if (progress < a.offset || progress > b.offset) continue;
            const float span = b.offset - a.offset;
            const float local = span > 1e-7f ? (progress - a.offset) / span : 1.0f;
            TimingFunction timing = spec.timing;
            if (a.timing && a.timing->has_value()) timing = **a.timing;
            const float eased = timing.evaluate(clamp01(local));
            out[property] = interpolate_css_value(property, a.value, b.value, eased, context);
            break;
        }
    }
    return out;
}

std::map<CssProperty, CssValue> sample_css_keyframes(
    const CssAnimationData& data, float directed_progress,
    const std::map<CssProperty, CssValue>& underlying,
    const CssLengthContext* context) {
    return sample_css_keyframes(data, data.spec, directed_progress, underlying, context);
}

CssLayerSample sample_css_layer(const CssLayer& layer,
                                const std::map<CssProperty, CssValue>& underlying) {
    CssLayerSample out;
    if (!layer.animation) return out;
    const AnimationSpec& spec = layer.spec_override ? *layer.spec_override
                                                    : layer.animation->spec;
    if (layer.timeline_driven) {
        out.phase.applies = true;
        out.phase.active = true;
        out.phase.progress = clamp01(layer.timeline_progress);
        if (spec.direction == AnimationDirection::Reverse ||
            spec.direction == AnimationDirection::AlternateReverse) {
            out.phase.progress = 1.0f - out.phase.progress;
        }
    } else {
        out.phase = compute_css_phase(spec, layer.local_time_ms, layer.loop_override);
    }
    out.applies = out.phase.applies;
    if (out.applies) {
        out.values = sample_css_keyframes(*layer.animation, spec, out.phase.progress,
                                          underlying, layer.length_context);
    }
    return out;
}

namespace {

CssTimelineResult apply_css_layers_impl(std::span<const CssLayer> layers,
                                        const Style& base_style, bool include_layout) {
    CssTimelineResult result;
    result.style = base_style;
    result.values = read_animatable_properties(base_style);
    for (const CssLayer& layer : layers) {
        if (!layer.animation) continue;
        const CssLayerSample sample = sample_css_layer(layer, result.values);
        result.any_active = result.any_active || sample.phase.active;
        if (!sample.applies) continue;
        result.any_applied = true;
        const Composition composition =
            (layer.spec_override ? layer.spec_override->composition
                                 : layer.animation->spec.composition);
        for (const auto& [property, animated] : sample.values) {
            if (property == CssProperty::T) continue;
            if (!include_layout && css_property_is_layout(property)) continue;
            if (composition == Composition::Replace) {
                result.values[property] = animated;
            } else if (composition == Composition::Add) {
                result.values[property] =
                    add_css_value(property, result.values[property], animated);
            } else {
                result.values[property] =
                    accumulate_css_value(property, result.values[property], animated);
            }
        }
    }
    write_animatable_properties(result.style, result.values);
    return result;
}

} // namespace

CssTimelineResult apply_css_layers(std::span<const CssLayer> layers,
                                   const Style& base_style) {
    return apply_css_layers_impl(layers, base_style, true);
}

CssTimelineResult apply_css_layers_paint_only(std::span<const CssLayer> layers,
                                              const Style& base_style) {
    return apply_css_layers_impl(layers, base_style, false);
}

} // namespace bamboo::anim
