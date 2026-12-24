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

#include <bamboo/anim/CssLayout.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::anim {
namespace {

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

bool equal_len(const Length& a, const Length& b) {
    return a.unit == b.unit && a.value == b.value;
}

bool equal_edges(const Edges& a, const Edges& b) {
    return a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.left == b.left;
}

} // namespace

bool css_property_affects_layout(CssProperty property) {
    return css_property_is_layout(property);
}

bool css_animation_has_layout(const CssAnimationData& data) {
    // Walks keyframes directly so checking for layout channels never allocates
    // (CssAnimationData::properties() builds a temporary vector).
    for (const Keyframe& frame : data.keyframes) {
        for (const auto& [property, value] : frame.values) {
            (void)value;
            if (css_property_affects_layout(property)) return true;
        }
    }
    return false;
}

bool css_layers_have_layout(std::span<const CssLayer> layers) {
    for (const CssLayer& layer : layers) {
        if (layer.animation && css_animation_has_layout(*layer.animation)) return true;
    }
    return false;
}

CssBaseLayout capture_css_layout_base(const Node& node) {
    const Style& s = node.style;
    CssBaseLayout base;
    base.valid = true;
    base.width = s.width;
    base.height = s.height;
    base.min_w = s.min_w;
    base.min_h = s.min_h;
    base.max_w = s.max_w;
    base.max_h = s.max_h;
    base.flex_basis = s.flex_basis;
    base.padding = s.padding;
    base.margin = s.margin;
    base.top = s.top;
    base.right = s.right;
    base.bottom = s.bottom;
    base.left = s.left;
    base.gap = s.gap;
    base.row_gap = s.row_gap;
    base.column_gap = s.column_gap;
    base.grow = s.grow;
    base.shrink = s.shrink;
    base.font_size = s.font_size;
    base.border_width = s.border_width;
    // Intrinsic measurement of the restored (auto) base style: the layout
    // engine fills Node::intrinsic_w/h during measure.
    base.auto_w = node.intrinsic_w;
    base.auto_h = node.intrinsic_h;
    base.base_rect = node.rect;
    return base;
}

void restore_css_layout_base(Style& s, const CssBaseLayout& b) {
    if (!b.valid) return;
    s.width = b.width;
    s.height = b.height;
    s.min_w = b.min_w;
    s.min_h = b.min_h;
    s.max_w = b.max_w;
    s.max_h = b.max_h;
    s.flex_basis = b.flex_basis;
    s.padding = b.padding;
    s.margin = b.margin;
    s.top = b.top;
    s.right = b.right;
    s.bottom = b.bottom;
    s.left = b.left;
    s.gap = b.gap;
    s.row_gap = b.row_gap;
    s.column_gap = b.column_gap;
    s.grow = b.grow;
    s.shrink = b.shrink;
    s.font_size = b.font_size;
    s.border_width = b.border_width;
}

bool style_layout_equal(const Style& a, const Style& b) {
    return equal_len(a.width, b.width) && equal_len(a.height, b.height) &&
           equal_len(a.min_w, b.min_w) && equal_len(a.min_h, b.min_h) &&
           equal_len(a.max_w, b.max_w) && equal_len(a.max_h, b.max_h) &&
           equal_len(a.flex_basis, b.flex_basis) &&
           equal_edges(a.padding, b.padding) && equal_edges(a.margin, b.margin) &&
           a.top == b.top && a.right == b.right && a.bottom == b.bottom &&
           a.left == b.left && a.gap == b.gap && a.row_gap == b.row_gap &&
           a.column_gap == b.column_gap && a.grow == b.grow && a.shrink == b.shrink &&
           a.font_size == b.font_size && a.border_width == b.border_width;
}

CssLengthContext css_length_context_for_node(const Frame& frame, NodeId id) {
    CssLengthContext ctx;
    if (id >= frame.node_count()) return ctx;
    const Node& node = frame.node(id);
    ctx.valid = true;
    ctx.auto_w = node.intrinsic_w;
    ctx.auto_h = node.intrinsic_h;
    if (node.parent != kInvalidNode && node.parent < frame.node_count()) {
        const Node& parent = frame.node(node.parent);
        const float pw = parent.rect.w - parent.style.padding.left - parent.style.padding.right -
                         parent.style.border_width * 2.0f;
        const float ph = parent.rect.h - parent.style.padding.top - parent.style.padding.bottom -
                         parent.style.border_width * 2.0f;
        ctx.reference_w = std::max(0.0f, pw);
        ctx.reference_h = std::max(0.0f, ph);
    } else {
        ctx.reference_w = frame.viewport().w;
        ctx.reference_h = frame.viewport().h;
    }
    if (ctx.auto_w <= 0.0f) ctx.auto_w = node.rect.w;
    if (ctx.auto_h <= 0.0f) ctx.auto_h = node.rect.h;
    return ctx;
}

bool css_layers_need_auto_measure(std::span<const CssLayer> layers) {
    for (const CssLayer& layer : layers) {
        if (!layer.animation) continue;
        for (const Keyframe& frame : layer.animation->keyframes) {
            for (const auto& [property, value] : frame.values) {
                if (!css_property_affects_layout(property)) continue;
                if (value.kind == CssValueKind::Length &&
                    value.length.unit == CssLength::Unit::Auto) {
                    return true;
                }
            }
        }
    }
    return false;
}

void copy_css_layout_properties(Style& dst, const Style& src) {
    dst.width = src.width;
    dst.height = src.height;
    dst.min_w = src.min_w;
    dst.min_h = src.min_h;
    dst.max_w = src.max_w;
    dst.max_h = src.max_h;
    dst.flex_basis = src.flex_basis;
    dst.padding = src.padding;
    dst.margin = src.margin;
    dst.top = src.top;
    dst.right = src.right;
    dst.bottom = src.bottom;
    dst.left = src.left;
    dst.gap = src.gap;
    dst.row_gap = src.row_gap;
    dst.column_gap = src.column_gap;
    dst.grow = src.grow;
    dst.shrink = src.shrink;
    dst.font_size = src.font_size;
    dst.border_width = src.border_width;
}

bool css_layers_need_parent_relayout(std::span<const CssLayer> layers) {
    for (const CssLayer& layer : layers) {
        if (!layer.animation) continue;
        for (const Keyframe& frame : layer.animation->keyframes) {
            for (const auto& [property, value] : frame.values) {
                (void)value;
                switch (property) {
                case CssProperty::FlexBasis:
                case CssProperty::FlexGrow:
                case CssProperty::FlexShrink:
                case CssProperty::MarginTop:
                case CssProperty::MarginRight:
                case CssProperty::MarginBottom:
                case CssProperty::MarginLeft:
                    return true;
                default:
                    break;
                }
            }
        }
    }
    return false;
}

CssLayoutSampleResult sample_css_layout_layers(std::span<const CssLayer> layers,
                                               const Style& base_style,
                                               const CssLengthContext& context,
                                               float base_w, float base_h) {
    CssLayoutSampleResult result;
    result.style = base_style;
    result.has_layout = css_layers_have_layout(layers);
    if (!result.has_layout) return result;

    // Allocation-free steady-state path: entries live in a thread_local vector
    // reused across frames, keyframe values are POD, and composition writes
    // straight into result.style. result.values stays empty for this path.
    struct Entry {
        float offset = 0.0f;
        CssValue value{};
        const std::optional<TimingFunction>* timing = nullptr;
    };
    static thread_local std::vector<Entry> entries;
    if (entries.capacity() < 32) entries.reserve(32);
    const auto& all_props = css_animatable_properties();
    const int prop_count = int(all_props.size());
    const auto prop_index = [&](CssProperty property) {
        for (int i = 0; i < prop_count; ++i)
            if (all_props[size_t(i)] == property) return i;
        return -1;
    };

    for (const CssLayer& layer : layers) {
        if (!layer.animation) continue;
        const AnimationSpec& spec =
            layer.spec_override ? *layer.spec_override : layer.animation->spec;
        CssPhase phase;
        if (layer.timeline_driven) {
            phase.applies = true;
            phase.active = true;
            phase.progress = clamp01(layer.timeline_progress);
            if (spec.direction == AnimationDirection::Reverse ||
                spec.direction == AnimationDirection::AlternateReverse) {
                phase.progress = 1.0f - phase.progress;
            }
        } else {
            phase = compute_css_phase(spec, layer.local_time_ms, layer.loop_override);
        }
        result.any_active = result.any_active || phase.active;
        if (!phase.applies) continue;
        result.any_applied = true;
        const float progress = clamp01(phase.progress);

        bool seen[64] = {};
        for (int i = 0; i < 64; ++i) seen[i] = false;
        for (const Keyframe& frame : layer.animation->keyframes) {
            for (const auto& [property, value] : frame.values) {
                (void)value;
                if (!css_property_affects_layout(property)) continue;
                const int idx = prop_index(property);
                if (idx >= 0 && idx < 64) seen[idx] = true;
            }
        }
        const Composition composition = spec.composition;
        for (int pi = 0; pi < prop_count; ++pi) {
            if (!seen[pi]) continue;
            const CssProperty property = all_props[size_t(pi)];
            entries.clear();
            for (const Keyframe& frame : layer.animation->keyframes) {
                const auto it = frame.values.find(property);
                if (it == frame.values.end()) continue;
                Entry entry;
                entry.offset = frame.offset;
                entry.value = resolve_auto_length(property, it->second, &context);
                entry.timing = &frame.timing;
                bool merged = false;
                for (Entry& existing : entries) {
                    if (std::fabs(existing.offset - entry.offset) < 1e-6f) {
                        existing = entry;
                        merged = true;
                        break;
                    }
                }
                if (!merged) entries.push_back(entry);
            }
            if (entries.empty()) continue;
            // insertion sort: keyframes are already mostly ordered and small.
            for (size_t i = 1; i < entries.size(); ++i) {
                Entry key = entries[i];
                size_t j = i;
                while (j > 0 && entries[j - 1].offset > key.offset) {
                    entries[j] = entries[j - 1];
                    --j;
                }
                entries[j] = key;
            }
            const CssValue fallback = resolve_auto_length(
                property, read_css_property(result.style, property), &context);
            const auto resolve_entry = [&](CssValue& value) {
                value = resolve_auto_length(property, value, &context);
            };
            if (entries.front().offset > 1e-6f) {
                Entry start;
                start.offset = 0.0f;
                start.value = fallback;
                start.timing = nullptr;
                entries.insert(entries.begin(), start);
            }
            if (entries.back().offset < 1.0f - 1e-6f) {
                Entry end;
                end.offset = 1.0f;
                end.value = fallback;
                end.timing = nullptr;
                entries.push_back(end);
            }
            CssValue sampled = entries.front().value;
            bool found = false;
            if (progress <= entries.front().offset) {
                sampled = entries.front().value;
                found = true;
            } else if (progress >= entries.back().offset) {
                sampled = entries.back().value;
                found = true;
            } else {
                for (size_t i = 0; i + 1 < entries.size(); ++i) {
                    const Entry& a = entries[i];
                    const Entry& b = entries[i + 1];
                    if (progress < a.offset || progress > b.offset) continue;
                    const float span = b.offset - a.offset;
                    const float local = span > 1e-7f ? (progress - a.offset) / span : 1.0f;
                    TimingFunction timing = spec.timing;
                    if (a.timing && a.timing->has_value()) timing = **a.timing;
                    const float eased = timing.evaluate(clamp01(local));
                    CssValue av = a.value, bv = b.value;
                    resolve_entry(av);
                    resolve_entry(bv);
                    sampled = interpolate_css_value(property, av, bv, eased, &context);
                    found = true;
                    break;
                }
            }
            if (!found) continue;
            result.auto_applied = result.auto_applied ||
                                  (sampled.kind == CssValueKind::Length &&
                                   sampled.length.unit == CssLength::Unit::Auto);
            CssValue final_value = sampled;
            if (composition == Composition::Add) {
                final_value = add_css_value(property, read_css_property(result.style, property),
                                            sampled);
            } else if (composition == Composition::Accumulate) {
                final_value = accumulate_css_value(property,
                                                   read_css_property(result.style, property),
                                                   sampled);
            }
            write_css_property(result.style, property, final_value, base_w, base_h);
        }
    }
    return result;
}

} // namespace bamboo::anim
