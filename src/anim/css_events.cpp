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

#include <bamboo/anim/CssEvents.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::anim {

const char* css_event_name(CssEventType type) {
    switch (type) {
    case CssEventType::AnimationStart: return "animationstart";
    case CssEventType::AnimationIteration: return "animationiteration";
    case CssEventType::AnimationEnd: return "animationend";
    case CssEventType::AnimationCancel: return "animationcancel";
    case CssEventType::TransitionRun: return "transitionrun";
    case CssEventType::TransitionEnd: return "transitionend";
    case CssEventType::TransitionCancel: return "transitioncancel";
    }
    return "unknown";
}

void track_css_events(CssEventTracker& tracker, std::string_view key,
                      std::string_view clip_name, const AnimationSpec& spec,
                      const CssPhase& phase, double local_ms, double wall_ms,
                      bool timeline_driven, const CssEventSink& emit) {
    if (timeline_driven) return;
    const double duration = std::max(0.0, spec.duration_ms);
    const double delay = spec.delay_ms;
    const bool infinite = spec.infinite;
    const double iterations = infinite ? 1e30 : std::max(0.0, spec.iterations);
    const double active_time = local_ms - delay;

    if (active_time >= 0.0 && !tracker.started && !tracker.finished) {
        tracker.started = true;
        if (emit) {
            CssEvent ev;
            ev.type = CssEventType::AnimationStart;
            ev.key.assign(key);
            ev.name.assign(clip_name);
            ev.timestamp_ms = wall_ms;
            ev.elapsed_ms = local_ms;
            emit(ev);
        }
    }

    if (phase.active && !tracker.finished) {
        int iteration = 0;
        if (duration > 1e-9) {
            iteration = int(std::floor(active_time / duration));
            if (iteration < 0) iteration = 0;
        }
        if (tracker.last_iteration < 0) {
            tracker.last_iteration = iteration;
        } else if (iteration > tracker.last_iteration) {
            const int target = iteration;
            for (int it = tracker.last_iteration + 1; it <= target; ++it) {
                if (it <= 0) continue;
                if (emit) {
                    CssEvent ev;
                    ev.type = CssEventType::AnimationIteration;
                    ev.key.assign(key);
                    ev.name.assign(clip_name);
                    ev.timestamp_ms = wall_ms;
                    ev.elapsed_ms = local_ms;
                    ev.iteration = it;
                    emit(ev);
                }
            }
            tracker.last_iteration = target;
        }
    }

    if (phase.finished && !tracker.finished && tracker.started) {
        tracker.finished = true;
        if (emit) {
            CssEvent ev;
            ev.type = CssEventType::AnimationEnd;
            ev.key.assign(key);
            ev.name.assign(clip_name);
            ev.timestamp_ms = wall_ms;
            ev.elapsed_ms = local_ms;
            ev.iteration = int(std::max(0.0, std::floor(iterations)));
            emit(ev);
        }
    }
    tracker.was_active = phase.active;
}

void cancel_css_events(CssEventTracker& tracker, std::string_view key,
                       std::string_view clip_name, double wall_ms,
                       const CssEventSink& emit) {
    if (!tracker.started || tracker.finished || tracker.cancelled) return;
    if (tracker.was_active) {
        tracker.cancelled = true;
        tracker.finished = true;
        if (emit) {
            CssEvent ev;
            ev.type = CssEventType::AnimationCancel;
            ev.key.assign(key);
            ev.name.assign(clip_name);
            ev.timestamp_ms = wall_ms;
            emit(ev);
        }
    }
}

void reset_css_events(CssEventTracker& tracker) { tracker = CssEventTracker{}; }

void emit_transition_event(const CssEventSink& emit, CssEventType type,
                           std::string_view key, std::string_view property,
                           double wall_ms, double elapsed_ms) {
    if (!emit) return;
    CssEvent ev;
    ev.type = type;
    ev.key.assign(key);
    ev.name.assign(property);
    ev.timestamp_ms = wall_ms;
    ev.elapsed_ms = elapsed_ms;
    emit(ev);
}

} // namespace bamboo::anim
