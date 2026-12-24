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
#include <bamboo/anim/AnimClip.hpp>
#include <bamboo/anim/CssEvents.hpp>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo {

class ComponentRegistry;

namespace anim {
class Library;
}

// One sampled clip handed to a component while it builds. `t` is the eased
// progress toward the target the component asked for; channels are the clip's
// other values at the same instant.
class AnimStep {
public:
    AnimStep() = default;
    explicit AnimStep(float t) : m_t(t) {}
    AnimStep(float t, const anim::Clip* clip, float phase)
        : m_t(t), m_phase(phase), m_clip(clip) {}
    AnimStep(float t, const anim::Clip* clip, float phase, std::string_view key,
             bool playing = true, double css_local_ms = 0.0, bool css_apply = false,
             bool css_active = true, bool css_loop = false,
             std::shared_ptr<const anim::AnimationSpec> css_spec = {})
        : m_key(key), m_t(t), m_phase(phase), m_clip(clip),
          m_playing(playing), m_css_local_ms(css_local_ms), m_css_apply(css_apply),
          m_css_active(css_active), m_css_loop(css_loop), m_css_spec(std::move(css_spec)) {}

    [[nodiscard]] float t() const { return m_t; }
    [[nodiscard]] float phase() const { return m_phase; }
    [[nodiscard]] bool playing() const { return m_playing; }
    [[nodiscard]] std::string_view key() const { return m_key; }
    [[nodiscard]] const anim::Clip* clip() const { return m_clip; }
    [[nodiscard]] bool is_css() const { return m_clip && m_clip->is_css(); }
    // CSS schema v2 players expose local animation time in milliseconds and
    // whether this instant applies values (fill/active and target on).
    [[nodiscard]] double css_local_ms() const { return m_css_local_ms; }
    [[nodiscard]] bool css_apply() const { return m_css_apply; }
    [[nodiscard]] bool css_active() const { return m_css_active; }
    [[nodiscard]] bool css_loop() const { return m_css_loop; }
    [[nodiscard]] const std::shared_ptr<const anim::AnimationSpec>& css_spec() const {
        return m_css_spec;
    }
    [[nodiscard]] float channel(std::string_view name, float fallback = 0.0f) const {
        return m_clip ? m_clip->sample(name, m_phase, fallback) : fallback;
    }

private:
    std::string_view m_key{};
    float m_t = 1.0f;
    float m_phase = 1.0f;
    const anim::Clip* m_clip = nullptr;
    bool m_playing = false;
    double m_css_local_ms = 0.0;
    bool m_css_apply = false;
    bool m_css_active = true;
    bool m_css_loop = false;
    std::shared_ptr<const anim::AnimationSpec> m_css_spec{};
};

// The animation runtime: clips from disk, one player per component instance and
// a monotonic clock. It stays inert until a host makes it live, so headless
// builds and tests keep every component exactly where its props put it.
//
// Identity is (component, role) plus the order in which a component asks
// during one build. A rebuild produces the same order for the same tree, which
// is what lets a player survive one: components never see node ids.
class Anim {
public:
    Anim();
    ~Anim();
    Anim(const Anim&) = delete;
    Anim& operator=(const Anim&) = delete;

    // The registry is where the per-component clip bindings live
    // (data/component.json → "animations").
    void attach(const ComponentRegistry& registry);
    void set_live(bool live);
    [[nodiscard]] bool live() const { return m_live; }

    // Overrides the embedded clips from <root>/anim. Empty means "look next to
    // the executable and under the current directory".
    void set_asset_root(std::string root);
    void reload();

    // Resets the per-build instance counters. Called by the host before every
    // build so a player keeps its identity across rebuilds.
    void begin_build();

    // Eased progress from where the clip currently is toward `target`, 0..1.
    // With animations off, with no clip bound or on first sight of an instance
    // this is just `target`.
    //
    // `loop` is a request, not a property of the data: a clip only repeats when
    // it declares "loop": true *and* the caller asks for it here.
    [[nodiscard]] AnimStep step(std::string_view component, std::string_view role,
                                float target, bool loop = false);

    // Same, with the clip named directly instead of resolved through the
    // component manifest. Used by action-driven clips that any component may
    // attach (the lift), and still checked against the clip's target/scope.
    [[nodiscard]] AnimStep play(std::string_view component, std::string_view role,
                                std::string_view clip_id, float target,
                                bool loop = false);

    // A player whose target is set by the code that triggers it, not by each
    // build. The returned key is stable across rebuilds for the same call
    // order; pass it to set_target()/toggle_target() from any callback.
    [[nodiscard]] AnimStep hold(std::string_view component, std::string_view role,
                                std::string_view clip_id, bool loop = false);

    // Paint-only player: the core samples it every frame and writes the whole
    // node's paint transform, so it never asks for a rebuild. Used by the lift
    // and by any action-driven motion that must not reflow. phase_offset
    // (0..1) starts a looping clip already advanced into its cycle, so several
    // nodes playing the same clip can run a staggered wave.
    [[nodiscard]] AnimStep motion(std::string_view component, std::string_view role,
                                  std::string_view clip_id, bool loop = false,
                                  float phase_offset = 0.0f);

    // Plays a CSS schema v2 clip by name with an optional start seek (local ms),
    // timing override and loop request. The returned step's key attaches to a
    // node with Element::motion(); the core samples the CSS layers every frame
    // (paint-only by default). active() reports non-paint-only CSS players.
    [[nodiscard]] AnimStep play_css(std::string_view component, std::string_view role,
                                    std::string_view clip_id, double start_ms = 0.0,
                                    const anim::AnimationSpec* timing_override = nullptr,
                                    bool loop = false, bool paint_only = true);
    // Current sample of a player by key, for the core's paint pass.
    [[nodiscard]] AnimStep sample(std::string_view key) const;
    // Keeps a paint-only player alive while some node still references its
    // key; the core calls this from its per-frame motion pass.
    void touch(std::string_view key);

    void set_target(std::string_view key, float target);
    // Restarts a looping paint-only player from phase 0 keeping its loop mode.
    void restart(std::string_view key);
    void toggle_target(std::string_view key);
    [[nodiscard]] float target(std::string_view key) const;

    // Jumps a player to `target` without easing, keeping its key and clip.
    // The component calls this when the value it follows changed for a reason
    // that is not a step of the animation itself (a caret changing line, a
    // layout swap) so the next step()/play() starts from there instead of
    // sliding across the jump.
    void snap(std::string_view key, float target);

    [[nodiscard]] const anim::Clip* clip(std::string_view id) const;
    // Every known clip, sorted by id (embedded set with disk overrides). Used
    // by galleries and catalog tests to enumerate animations from data.
    [[nodiscard]] std::vector<const anim::Clip*> clips() const;
    // Host clock. Defaults to the steady clock; tests can swap in a fake one
    // to advance every player deterministically without sleeping.
    void set_clock(std::function<double()> clock);
    [[nodiscard]] double now() const;
    // Global CSS lifecycle event callback (animationstart/iteration/end/cancel)
    // fired from player samples with the current clock timestamp. Empty
    // callback keeps the zero-cost path.
    void set_event_callback(std::function<void(const anim::CssEvent&)> cb);

    // Eased value of a transition that started at `start`, for paint-time
    // transitions the core owns (hover).
    [[nodiscard]] float mix(std::string_view clip_id, float from, float to,
                            double start) const;
    // Component-aware form: rejects a clip whose scope/target does not admit
    // the caller. The core uses this for hover.
    [[nodiscard]] float mix(std::string_view component, std::string_view clip_id,
                            float from, float to, double start) const;

    // Re-reads clips from disk when a JSON changed. Returns true when the
    // library was replaced and the host should rebuild. `force` skips the poll
    // interval (tests, or a manual reload key).
    bool poll_assets(bool force = false);

    // Seconds until the next frame this runtime would visibly change, or
    // infinity when nothing is playing.
    [[nodiscard]] double next_wake() const {
        if (m_wake > 0.0 && m_external_wake > 0.0) return std::min(m_wake, m_external_wake);
        return m_wake > 0.0 ? m_wake : m_external_wake;
    }
    // True on the loop iteration whose animation deadline elapsed (or after
    // request_sample()), so hosts sample/repaint only on due frames.
    [[nodiscard]] bool due() const { return m_due; }
    // Forces one sample pass on the next tick (rebuilds, hover/input edges).
    void request_sample() { m_force_due = true; }
    // Moves the next wake to now for a player state/target change.
    void wake_now() { wake_at(now_seconds()); }
    // Host-owned deadline (hover transitions, FLIP, transitions runtime).
    // Combined with the player deadlines so one wait sleeps until the earliest.
    void wake_at(double when);
    void schedule_frame(double seconds_from_now);
    // True while at least one state clip is still travelling toward its target.
    // State clips are sampled by the component during a build, so a host that
    // shows them must rebuild while this is true, not only repaint.
    [[nodiscard]] bool active() const;
    void tick();
    [[nodiscard]] size_t players() const { return m_players.size(); }

private:
    struct Player {
        const anim::Clip* clip = nullptr;
        float from = 1.0f;
        float to = 1.0f;
        float out = 1.0f;
        float phase = 1.0f;
        double start = 0.0;
        double end = 0.0;
        double touched = 0.0;
        bool active = false;
        bool looping = false;
        bool paint_only = false;
        // CSS schema v2 player state.
        bool css = false;
        bool css_target_on = false;
        bool css_always_on = false;
        bool css_loop = false;
        double css_start = 0.0;
        double css_offset_ms = 0.0;
        std::shared_ptr<const anim::AnimationSpec> css_override{};
        mutable anim::CssEventTracker events{};
    };

    void ensure_loaded() const;
    [[nodiscard]] double now_seconds() const;
    [[nodiscard]] std::string instance_key(std::string_view component, std::string_view role);
    void retarget(Player& player, float target, double now);
    [[nodiscard]] AnimStep sampled(const std::string& key, const anim::Clip* clip,
                                   float target, bool retain, bool loop,
                                   bool paint_only = false, float phase_offset = 0.0f);
    [[nodiscard]] AnimStep sample_css_key(std::string_view key) const;
    [[nodiscard]] anim::AnimationSpec effective_css_spec(const Player& player) const;
    [[nodiscard]] double css_local_ms(const Player& player, double now,
                                      const anim::AnimationSpec& spec) const;
    void reject(std::string_view component, const anim::Clip& clip) const;

    std::unique_ptr<anim::Library> m_library;
    const ComponentRegistry* m_registry = nullptr;
    std::string m_asset_root;
    std::map<std::string, Player, std::less<>> m_players;
    std::map<std::string, int, std::less<>> m_calls;
    mutable std::set<std::string, std::less<>> m_warned;
    double m_wake = 0.0;
    double m_external_wake = 0.0;
    double m_last_poll = 0.0;
    bool m_due = false;
    bool m_force_due = true;
    bool m_live = false;
    std::function<double()> m_clock;
    std::function<void(const anim::CssEvent&)> m_event_cb;
    // Lazily loaded on first use, including from const accessors.
    mutable bool m_loaded = false;
};

} // namespace bamboo
