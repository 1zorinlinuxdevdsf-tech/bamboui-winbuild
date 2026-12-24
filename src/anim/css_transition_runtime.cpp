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

#include <bamboo/anim/CssTransitionRuntime.hpp>

#include <bamboo/core/frame.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::anim {

namespace {

bool value_equal(const CssValue& a, const CssValue& b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CssValueKind::Number: return std::fabs(a.number - b.number) < 1e-6f;
    case CssValueKind::Color:
        return a.color.r == b.color.r && a.color.g == b.color.g &&
               a.color.b == b.color.b && a.color.a == b.color.a;
    case CssValueKind::Radius:
        return a.radius.tl == b.radius.tl && a.radius.tr == b.radius.tr &&
               a.radius.br == b.radius.br && a.radius.bl == b.radius.bl;
    case CssValueKind::Shadow:
        if (a.shadows.count != b.shadows.count) return false;
        for (int i = 0; i < a.shadows.count; ++i) {
            const ShadowLayer& x = a.shadows.layers[i];
            const ShadowLayer& y = b.shadows.layers[i];
            if (x.dx != y.dx || x.dy != y.dy || x.blur != y.blur || x.spread != y.spread ||
                x.color.r != y.color.r || x.color.g != y.color.g ||
                x.color.b != y.color.b || x.color.a != y.color.a)
                return false;
        }
        return true;
    case CssValueKind::Transform: {
        const Transform2D x = resolve_transform(a.transform);
        const Transform2D y = resolve_transform(b.transform);
        return std::fabs(x.tx_px - y.tx_px) < 1e-5f &&
               std::fabs(x.ty_px - y.ty_px) < 1e-5f &&
               std::fabs(x.tx_pct - y.tx_pct) < 1e-5f &&
               std::fabs(x.ty_pct - y.ty_pct) < 1e-5f &&
               std::fabs(x.scale_x - y.scale_x) < 1e-5f &&
               std::fabs(x.scale_y - y.scale_y) < 1e-5f &&
               std::fabs(x.rotate_deg - y.rotate_deg) < 1e-4f &&
               std::fabs(x.rotate_x_deg - y.rotate_x_deg) < 1e-4f &&
               std::fabs(x.rotate_y_deg - y.rotate_y_deg) < 1e-4f &&
               std::fabs(x.skew_x_deg - y.skew_x_deg) < 1e-4f &&
               std::fabs(x.translate_z - y.translate_z) < 1e-5f;
    }
    case CssValueKind::Blur: return std::fabs(a.blur - b.blur) < 1e-5f;
    case CssValueKind::Length:
        return a.length.unit == b.length.unit &&
               std::fabs(a.length.value - b.length.value) < 1e-5f;
    case CssValueKind::Filter: return filter_lists_equal(a.filter, b.filter);
    case CssValueKind::ClipPath: return clip_paths_equal(a.clip_path, b.clip_path);
    case CssValueKind::Gradient:
        if (a.gradient.enabled != b.gradient.enabled || a.gradient.kind != b.gradient.kind)
            return false;
        if (std::fabs(a.gradient.angle - b.gradient.angle) > 1e-4f) return false;
        const int ca = a.gradient.stop_count > 0 ? a.gradient.stop_count : 2;
        const int cb = b.gradient.stop_count > 0 ? b.gradient.stop_count : 2;
        if (ca != cb) return false;
        for (int i = 0; i < ca; ++i) {
            const Color x = a.gradient.stop_count > 0 ? a.gradient.stops[i].color
                             : (i == 0 ? a.gradient.from : a.gradient.to);
            const Color y = b.gradient.stop_count > 0 ? b.gradient.stops[i].color
                             : (i == 0 ? b.gradient.from : b.gradient.to);
            if (x.r != y.r || x.g != y.g || x.b != y.b || x.a != y.a) return false;
        }
        return true;
    }
    return true;
}

void cancel_active(TransitionRun& run, CssTransitionRuntime* self, std::string_view key,
                   double now_ms, const CssEventSink& emit) {
    (void)self;
    if (run.active) {
        emit_transition_event(emit, CssEventType::TransitionCancel, key, "", now_ms,
                              now_ms - run.start_ms);
    }
}

} // namespace

const char* transition_property_name(CssProperty property) {
    return css_property_name(property);
}

bool transition_style_differs(const Style& a, const Style& b) {
    for (const CssProperty property : css_animatable_properties()) {
        if (property == CssProperty::T) continue;
        if (!value_equal(read_css_property(a, property), read_css_property(b, property)))
            return true;
    }
    return false;
}

std::string transition_node_key(const Frame& frame, NodeId id) {
    if (id >= frame.node_count()) return {};
    const Node& node = frame.node(id);
    if (!node.key.empty()) {
        std::string out = node.component;
        out += '/';
        out += node.key;
        return out;
    }
    std::vector<NodeId> chain;
    NodeId cur = id;
    while (cur != kInvalidNode && cur < frame.node_count()) {
        chain.push_back(cur);
        if (cur == frame.root()) break;
        cur = frame.node(cur).parent;
    }
    std::string out;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        const Node& n = frame.node(*it);
        if (!n.key.empty()) {
            out += '/';
            out += n.key;
        } else {
            int index = 0;
            if (n.parent != kInvalidNode && n.parent < frame.node_count()) {
                const Node& parent = frame.node(n.parent);
                for (const NodeId c : parent.children) {
                    if (c == *it) break;
                    ++index;
                }
            }
            out += '/';
            out += n.component.empty() ? std::string("n") : n.component;
            out += '#';
            out += std::to_string(index);
        }
    }
    return out;
}

bool CssTransitionRuntime::update(std::string_view key, const Style& target,
                                  std::shared_ptr<const TransitionList> specs,
                                  double now_ms, const CssEventSink& emit) {
    if (!specs || specs->specs.empty()) return false;
    const std::string map_key(key);
    auto it = m_runs.find(map_key);
    if (it == m_runs.end()) {
        TransitionRun run;
        run.to = target;
        run.current = target;
        run.specs = std::move(specs);
        run.start_ms = now_ms;
        run.duration_ms = 0.0;
        run.active = false;
        m_runs.emplace(map_key, std::move(run));
        return false;
    }
    TransitionRun& run = it->second;
    if (!transition_style_differs(run.to, target)) {
        run.specs = std::move(specs);
        return false;
    }
    Style from = run.to;
    if (run.active) {
        const double elapsed = (now_ms - run.start_ms);
        bool done = false;
        from = blend_transition_style(run.from, run.to, *run.specs, elapsed, &done);
        for (const TransitionSpec& spec : run.specs->specs) {
            const CssProperty prop = spec.property;
            emit_transition_event(emit, CssEventType::TransitionCancel, key,
                                  css_property_name(prop), now_ms, elapsed);
        }
    } else {
        run.current = run.to;
    }
    run.from = from;
    run.current = from;
    run.to = target;
    run.specs = std::move(specs);
    run.start_ms = now_ms;
    run.duration_ms = transition_total_ms(*run.specs);
    run.active = run.duration_ms > 0.0;
    if (run.active) {
        for (const TransitionSpec& spec : run.specs->specs) {
            if (spec.duration_ms <= 0.0 && spec.delay_ms <= 0.0) continue;
            emit_transition_event(emit, CssEventType::TransitionRun, key,
                                  css_property_name(spec.property), now_ms, 0.0);
        }
    } else {
        run.current = target;
        for (const TransitionSpec& spec : run.specs->specs) {
            emit_transition_event(emit, CssEventType::TransitionEnd, key,
                                  css_property_name(spec.property), now_ms, 0.0);
        }
    }
    return run.active;
}

bool CssTransitionRuntime::sample(std::string_view key, Style& out, double now_ms,
                                  const CssEventSink& emit) {
    auto it = m_runs.find(std::string(key));
    if (it == m_runs.end()) return false;
    TransitionRun& run = it->second;
    if (!run.active) {
        out = run.to;
        return false;
    }
    const double elapsed = now_ms - run.start_ms;
    bool done = false;
    run.current = blend_transition_style(run.from, run.to, *run.specs, elapsed, &done);
    out = run.current;
    if (done || elapsed >= run.duration_ms) {
        run.current = run.to;
        out = run.to;
        run.active = false;
        if (run.specs) {
            for (const TransitionSpec& spec : run.specs->specs) {
                const double end_ms = spec.delay_ms + std::max(0.0, spec.duration_ms);
                if (elapsed + 1e-6 >= end_ms) {
                    emit_transition_event(emit, CssEventType::TransitionEnd, key,
                                          css_property_name(spec.property), now_ms,
                                          elapsed);
                }
            }
        }
        return false;
    }
    if (run.specs) {
        for (const TransitionSpec& spec : run.specs->specs) {
            const double end_ms = spec.delay_ms + std::max(0.0, spec.duration_ms);
            if (elapsed >= end_ms && run.last_event_ms < end_ms) {
                emit_transition_event(emit, CssEventType::TransitionEnd, key,
                                      css_property_name(spec.property), now_ms, end_ms);
                run.last_event_ms = end_ms;
            }
        }
    }
    return true;
}

bool CssTransitionRuntime::active(std::string_view key) const {
    auto it = m_runs.find(std::string(key));
    return it != m_runs.end() && it->second.active;
}

bool CssTransitionRuntime::any_active() const {
    for (const auto& [key, run] : m_runs) {
        (void)key;
        if (run.active) return true;
    }
    return false;
}

const Style* CssTransitionRuntime::target_of(std::string_view key) const {
    auto it = m_runs.find(std::string(key));
    return it == m_runs.end() ? nullptr : &it->second.to;
}

void CssTransitionRuntime::erase(std::string_view key, double now_ms,
                                 const CssEventSink& emit) {
    auto it = m_runs.find(std::string(key));
    if (it == m_runs.end()) return;
    cancel_active(it->second, this, key, now_ms, emit);
    m_runs.erase(it);
}

} // namespace bamboo::anim
