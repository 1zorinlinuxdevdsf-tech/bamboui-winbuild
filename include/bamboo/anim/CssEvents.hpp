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
#include <bamboo/anim/CssEffect.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace bamboo::anim {

// Lifecycle events emitted by the CSS animation and transition runtime.
// Timestamps are wall-clock milliseconds from the injected Anim clock, elapsed
// is local animation time (or transition time) in milliseconds.
enum class CssEventType : uint8_t {
    AnimationStart,
    AnimationIteration,
    AnimationEnd,
    AnimationCancel,
    TransitionRun,
    TransitionEnd,
    TransitionCancel,
};

struct CssEvent {
    CssEventType type = CssEventType::AnimationStart;
    std::string key;      // player/node key
    std::string name;     // clip id or transition property name
    double timestamp_ms = 0.0;
    double elapsed_ms = 0.0;
    int iteration = 0;
};

[[nodiscard]] const char* css_event_name(CssEventType type);

// Per-player tracker: remembers which boundaries were already reported so a
// sample at an arbitrary fake-clock time emits start/iteration/end exactly
// once. Fixed POD, no allocations.
struct CssEventTracker {
    bool started = false;
    bool finished = false;
    bool cancelled = false;
    bool was_active = false;
    int last_iteration = -1;
};

using CssEventSink = std::function<void(const CssEvent&)>;

// Collects animationstart/iteration/end for one player sample. phase is the
// result of compute_css_phase at local_ms. timeline_driven players skip
// clock-based events (their progress is not time).
void track_css_events(CssEventTracker& tracker, std::string_view key,
                      std::string_view clip_name, const AnimationSpec& spec,
                      const CssPhase& phase, double local_ms, double wall_ms,
                      bool timeline_driven, const CssEventSink& emit);

// Emits animationcancel when an active player is cancelled.
void cancel_css_events(CssEventTracker& tracker, std::string_view key,
                       std::string_view clip_name, double wall_ms,
                       const CssEventSink& emit);
void reset_css_events(CssEventTracker& tracker);

// Transition event helpers (run/end/cancel share the same event type).
void emit_transition_event(const CssEventSink& emit, CssEventType type,
                           std::string_view key, std::string_view property,
                           double wall_ms, double elapsed_ms);

} // namespace bamboo::anim
