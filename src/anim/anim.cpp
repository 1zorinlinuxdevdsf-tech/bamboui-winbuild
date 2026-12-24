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

#include <bamboo/anim/anim.hpp>

#include <bamboo/anim/CssEffect.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/core/log.hpp>

#include "library.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace bamboo {

namespace {

double clock_seconds() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

float clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }

// Animation frames wake on the next scheduled deadline. Paint-only players
// may declare a lower paint_hz; everything else follows a 60 Hz cadence so
// an idle lightweight loop never spins at hundreds of fps.
constexpr double kAnimFrameSeconds = 1.0 / 60.0;

double next_paint_deadline(double now, bool paint_only, const anim::Clip* clip) {
    if (paint_only && clip && clip->paint_hz > 0.0f) {
        const double hz = double(clip->paint_hz);
        double next = (std::floor(now * hz) + 1.0) / hz;
        if (next <= now + 1e-9) next += 1.0 / hz;
        return next;
    }
    return now + kAnimFrameSeconds;
}

} // namespace

Anim::Anim() : m_library(std::make_unique<anim::Library>()) {}
Anim::~Anim() = default;

double Anim::now_seconds() const {
    return m_clock ? m_clock() : clock_seconds();
}

void Anim::set_clock(std::function<double()> clock) { m_clock = std::move(clock); }

void Anim::wake_at(double when) {
    if (when <= 0.0) return;
    m_external_wake = m_external_wake == 0.0 ? when : std::min(m_external_wake, when);
}

void Anim::schedule_frame(double seconds_from_now) {
    wake_at(now_seconds() + (seconds_from_now > 0.0 ? seconds_from_now : kAnimFrameSeconds));
}

void Anim::attach(const ComponentRegistry& registry) {
    if (m_registry == &registry) return;
    m_registry = &registry;
    m_players.clear();
    m_calls.clear();
    m_warned.clear();
    // A different registry means different clip bindings.
    if (m_loaded) reload();
}

void Anim::set_live(bool live) {
    if (m_live == live) return;
    m_live = live;
    m_players.clear();
    m_calls.clear();
    m_warned.clear();
    m_wake = 0.0;
    m_external_wake = 0.0;
    m_last_poll = 0.0;
}

void Anim::set_asset_root(std::string root) {
    m_asset_root = std::move(root);
    if (m_loaded) reload();
}

void Anim::ensure_loaded() const {
    if (m_loaded) return;
    m_loaded = true;
    m_library->load(m_asset_root);
}

void Anim::begin_build() { m_calls.clear(); }

void Anim::reload() {
    m_loaded = false;
    m_players.clear();
    m_calls.clear();
    m_warned.clear();
    m_last_poll = 0.0;
    ensure_loaded();
}

anim::AnimationSpec Anim::effective_css_spec(const Player& player) const {
    anim::AnimationSpec spec;
    if (player.clip && player.clip->css) spec = player.clip->css->spec;
    if (player.css_override) spec = *player.css_override;
    if (player.css_loop) spec.infinite = true;
    return spec;
}

double Anim::css_local_ms(const Player& player, double now,
                          const anim::AnimationSpec& spec) const {
    if (spec.play_state == anim::PlayState::Paused) return player.css_offset_ms;
    return (now - player.css_start) * 1000.0 + player.css_offset_ms;
}

std::string Anim::instance_key(std::string_view component, std::string_view role) {
    std::string base(component);
    base += '/';
    base += role;
    const int index = m_calls[base]++;
    base += '#';
    base += std::to_string(index);
    return base;
}

void Anim::retarget(Player& player, float target, double now) {
    // Retarget from the value on screen, not from the clip's start: a switch
    // toggled twice in a row reverses without a jump. `out` only tracks the
    // last asked value, and paint-only players are sampled (const) every frame
    // without writing it, so while one is mid-flight (a splitter press) it is
    // still at its old value: derive the current sample from the clock.
    float current = player.out;
    if (player.active && player.clip && player.clip->duration > 0.0f) {
        const double elapsed = now - player.start;
        const float phase =
            clamp01(float(elapsed / double(player.clip->duration)));
        current = player.from + (player.to - player.from) * player.clip->eased(phase);
    }
    player.from = current;
    player.out = current;
    player.to = target;
    player.start = now;
    player.end = now + (player.clip ? double(player.clip->duration) : 0.0);
    player.active = player.clip && player.clip->duration > 0.0f;
    player.touched = now;
    if (player.active) {
        m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
    }
}

void Anim::reject(std::string_view component, const anim::Clip& clip) const {
    std::string key(component);
    key += '|';
    key += clip.id;
    if (!m_warned.insert(std::move(key)).second) return;
    BAMBOO_WARN("anim: clip '%s' (scope=%s target=%s) rejected for component '%s'",
                clip.id.c_str(), clip.scope.c_str(), clip.target.c_str(),
                std::string(component).c_str());
}

AnimStep Anim::sampled(const std::string& key, const anim::Clip* clip, float target,
                       bool retain, bool loop, bool paint_only, float phase_offset) {
    const double now = now_seconds();
    const bool want_loop = loop && clip->loop;
    if (loop && !clip->loop) {
        const std::string warning = clip->id + "|loop";
        if (m_warned.insert(warning).second) {
            BAMBOO_WARN("anim: '%s' is not loopable; playing it once", clip->id.c_str());
        }
    }
    if (clip->is_css()) {
        auto [player_it, player_inserted] = m_players.try_emplace(key);
        (void)player_inserted;
        Player& player = player_it->second;
        const std::string_view stable_key = player_it->first;
        if (!player.clip || player.clip != clip) {
            player = Player{};
            player.clip = clip;
            player.css = true;
            player.paint_only = paint_only;
            player.css_loop = want_loop;
            player.css_start = now;
            float offset = std::fmod(phase_offset, 1.0f);
            if (offset < 0.0f) offset += 1.0f;
            player.css_offset_ms = double(offset) * double(clip->duration) * 1000.0;
            player.touched = now;
            if (want_loop) {
                player.css_target_on = true;
                player.to = 1.0f;
            } else {
                const bool initial_on = !retain && target > 0.5f;
                player.css_target_on = initial_on;
                player.to = initial_on ? 1.0f : (retain ? 0.0f : target);
                player.from = player.to;
                player.out = player.to;
            }
            player.active = player.css_target_on;
            player.looping = player.css_target_on &&
                             (want_loop || clip->css->spec.infinite);
            if (player.active) {
                m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
            }
            return sample_css_key(stable_key);
        }
        player.paint_only = paint_only;
        player.touched = now;
        if (want_loop != player.css_loop) {
            player.css_loop = want_loop;
            if (want_loop) {
                player.css_target_on = true;
                player.css_start = now;
                player.css_offset_ms = 0.0;
            }
        }
        if (!retain) {
            const bool on = target > 0.5f;
            player.to = target;
            if (on != player.css_target_on && !player.css_always_on) {
                player.css_target_on = on;
                player.from = player.out;
                if (on) {
                    player.css_start = now;
                    player.css_offset_ms = 0.0;
                }
            }
        }
        player.active = player.css_always_on || player.css_target_on;
        player.looping = player.active &&
                         (player.css_loop || clip->css->spec.infinite);
        if (player.active) {
            const double frame = next_paint_deadline(now, player.paint_only, player.clip);
            m_wake = m_wake == 0.0 ? frame : std::min(m_wake, frame);
        }
        return sample_css_key(stable_key);
    }

    auto [player_it, player_inserted] = m_players.try_emplace(key);
    (void)player_inserted;
    Player& player = player_it->second;
    const std::string_view stable_key = player_it->first;
    if (!player.clip || player.clip != clip) {
        // First sight of this instance: it is already where its props say, so
        // a window opening with ten switches never plays ten animations. A
        // loop that the code explicitly requested starts at its beginning.
        player = Player{};
        player.clip = clip;
        player.looping = want_loop;
        player.paint_only = paint_only;
        float offset = std::fmod(phase_offset, 1.0f);
        if (offset < 0.0f) offset += 1.0f;
        player.start = now - double(offset) * double(clip->duration);
        player.touched = now;
        if (want_loop) {
            player.from = 0.0f;
            player.to = 1.0f;
            player.out = 0.0f;
            player.phase = 0.0f;
            player.end = now + double(clip->duration);
            player.active = true;
            m_wake = m_wake == 0.0 ? player.end : std::min(m_wake, player.end);
            return AnimStep(player.out, clip, player.phase, stable_key, true);
        }
        const float initial = retain ? 0.0f : target;
        player.from = initial;
        player.to = initial;
        player.out = initial;
        player.phase = 1.0f;
        player.end = now;
        player.active = false;
        return AnimStep(initial, clip, 1.0f, stable_key, false);
    }
    player.paint_only = paint_only;

    if (want_loop != player.looping) {
        player.looping = want_loop;
        if (want_loop) {
            player.from = player.out;
            player.to = 1.0f;
            player.phase = 0.0f;
            player.start = now;
            player.end = now + double(clip->duration);
            player.active = true;
        } else {
            player.from = player.out;
            player.start = now;
            player.end = now + double(clip->duration);
            player.active = player.to != player.from;
            if (player.active) m_wake = m_wake == 0.0 ? player.end
                                                      : std::min(m_wake, player.end);
        }
    }

    if (!player.looping) {
        const float next = retain ? player.to : target;
        if (next != player.to) retarget(player, next, now);
    }
    player.touched = now;

    if (player.looping) {
        const double duration = double(clip->duration);
        const double elapsed = now - player.start;
        const float u = duration > 0.0
                            ? float(std::fmod(elapsed, duration) / duration)
                            : 0.0f;
        player.phase = clamp01(u);
        player.out = player.from + (player.to - player.from) * clip->eased(player.phase);
        player.active = true;
        if (player.paint_only) {
            const double frame = next_paint_deadline(now, player.paint_only, player.clip);
            m_wake = m_wake == 0.0 ? frame : std::min(m_wake, frame);
        } else {
            // State loops are sampled by a rebuild, so keep the host awake.
            m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
        }
        return AnimStep(player.out, clip, player.phase, stable_key, true);
    }

    const double elapsed = now - player.start;
    const float u = clip->duration > 0.0f ? float(elapsed / double(clip->duration)) : 1.0f;
    if (u >= 1.0f) {
        player.phase = 1.0f;
        player.out = player.to;
        player.active = false;
    } else {
        player.phase = clamp01(u);
        player.out = player.from + (player.to - player.from) * clip->eased(player.phase);
        player.active = true;
        m_wake = m_wake == 0.0 ? player.end : std::min(m_wake, player.end);
    }
    return AnimStep(player.out, clip, player.phase, stable_key, player.active);
}

AnimStep Anim::step(std::string_view component, std::string_view role, float target,
                    bool loop) {
    if (!m_live) return AnimStep(target);
    ensure_loaded();

    const std::string key = instance_key(component, role);
    const std::string_view clip_id =
        m_registry ? m_registry->animation(component, role) : std::string_view{};
    const anim::Clip* clip = clip_id.empty() ? nullptr : m_library->find(clip_id);
    if (!clip) return AnimStep(target);
    if (!clip->allows(component)) {
        reject(component, *clip);
        return AnimStep(target);
    }
    return sampled(key, clip, target, false, loop);
}

AnimStep Anim::play(std::string_view component, std::string_view role,
                    std::string_view clip_id, float target, bool loop) {
    if (!m_live) return AnimStep(target);
    ensure_loaded();

    const std::string key = instance_key(component, role);
    const anim::Clip* clip = clip_id.empty() ? nullptr : m_library->find(clip_id);
    if (!clip) return AnimStep(target);
    if (!clip->allows(component)) {
        reject(component, *clip);
        return AnimStep(target);
    }
    return sampled(key, clip, target, false, loop);
}

AnimStep Anim::hold(std::string_view component, std::string_view role,
                    std::string_view clip_id, bool loop) {
    if (!m_live) return AnimStep(0.0f);
    ensure_loaded();

    const std::string key = instance_key(component, role);
    const anim::Clip* clip = clip_id.empty() ? nullptr : m_library->find(clip_id);
    if (!clip) return AnimStep(0.0f);
    if (!clip->allows(component)) {
        reject(component, *clip);
        return AnimStep(0.0f);
    }
    return sampled(key, clip, 0.0f, true, loop);
}

AnimStep Anim::motion(std::string_view component, std::string_view role,
                      std::string_view clip_id, bool loop, float phase_offset) {
    if (!m_live) return AnimStep(0.0f);
    ensure_loaded();

    const std::string key = instance_key(component, role);
    const anim::Clip* clip = clip_id.empty() ? nullptr : m_library->find(clip_id);
    if (!clip) return AnimStep(0.0f);
    if (!clip->allows(component)) {
        reject(component, *clip);
        return AnimStep(0.0f);
    }
    return sampled(key, clip, 0.0f, true, loop, true, phase_offset);
}

AnimStep Anim::sample_css_key(std::string_view key) const {
    const auto it = m_players.find(key);
    if (it == m_players.end() || !it->second.clip || !it->second.clip->is_css()) {
        return AnimStep(0.0f);
    }
    const Player& player = it->second;
    double now = now_seconds();
    const anim::AnimationSpec spec = effective_css_spec(player);
    if (player.paint_only && player.clip->paint_hz > 0.0f) {
        const double rate = double(player.clip->paint_hz);
        now = std::floor(now * rate) / rate;
        // Quantizing can land just before the player started; clamp so the
        // first sample is local time 0 instead of a negative (before-phase)
        // instant for fill:none/both loops.
        if (now < player.css_start) now = player.css_start;
    }
    const double local = css_local_ms(player, now, spec);
    const bool timeline_driven = spec.timeline.type != anim::TimelineType::Time;
    anim::CssPhase phase = timeline_driven ? anim::CssPhase{} : anim::compute_css_phase(spec, local);
    if (timeline_driven) {
        phase.applies = true;
        phase.active = true;
        phase.progress = 0.0f;
    }
    const bool requested = player.css_always_on || player.css_target_on;
    const bool running = spec.play_state == anim::PlayState::Running;
    const bool apply = requested && phase.applies;
    const bool active = requested && phase.active && running;
    if (m_event_cb) {
        anim::track_css_events(player.events, key, player.clip->id, spec, phase, local,
                               now_seconds() * 1000.0, timeline_driven, m_event_cb);
    }
    return AnimStep(timeline_driven ? 0.0f : phase.progress, player.clip,
                    timeline_driven ? 0.0f : phase.progress, it->first, active, local,
                    apply, active, player.css_loop, player.css_override);
}

AnimStep Anim::play_css(std::string_view component, std::string_view role,
                        std::string_view clip_id, double start_ms,
                        const anim::AnimationSpec* timing_override, bool loop,
                        bool paint_only) {
    if (!m_live) return AnimStep(0.0f);
    ensure_loaded();
    const std::string key = instance_key(component, role);
    const anim::Clip* clip = clip_id.empty() ? nullptr : m_library->find(clip_id);
    if (!clip) return AnimStep(0.0f);
    if (!clip->allows(component)) {
        reject(component, *clip);
        return AnimStep(0.0f);
    }
    if (!clip->is_css()) {
        const std::string warning = clip->id + "|css";
        if (m_warned.insert(warning).second) {
            BAMBOO_WARN("anim: '%s' is not a CSS schema 2 clip", clip->id.c_str());
        }
        return AnimStep(0.0f);
    }
    const double now = now_seconds();
    auto [player_it, player_inserted] = m_players.try_emplace(key);
    (void)player_inserted;
    Player& player = player_it->second;
    const std::string_view stable_key = player_it->first;
    player = Player{};
    player.clip = clip;
    player.css = true;
    player.css_always_on = true;
    player.css_loop = loop || clip->css->spec.infinite;
    player.css_start = now;
    player.css_offset_ms = start_ms;
    if (timing_override) {
        player.css_override = std::make_shared<anim::AnimationSpec>(*timing_override);
    }
    player.paint_only = paint_only;
    player.from = 0.0f;
    player.to = 1.0f;
    player.out = 0.0f;
    player.phase = 0.0f;
    player.touched = now;
    player.active = true;
    player.looping = player.css_loop;
    m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
    return sample_css_key(stable_key);
}

AnimStep Anim::sample(std::string_view key) const {
    const auto it = m_players.find(key);
    if (it == m_players.end() || !it->second.clip) return AnimStep(0.0f);
    if (it->second.clip->is_css()) return sample_css_key(it->first);

    const Player& player = it->second;
    double now = now_seconds();
    const double duration = double(player.clip->duration);
    if (player.paint_only && player.clip->paint_hz > 0.0f) {
        // Quantize the shared clock to the clip's paint cadence so every
        // staggered node in the same clip advances on the same tick.
        const double rate = double(player.clip->paint_hz);
        now = std::floor(now * rate) / rate;
    }
    const double elapsed = now - player.start;

    if (player.looping) {
        const float u = duration > 0.0
                            ? float(std::fmod(elapsed, duration) / duration)
                            : 0.0f;
        const float phase = clamp01(u);
        const float out =
            player.from + (player.to - player.from) * player.clip->eased(phase);
        return AnimStep(out, player.clip, phase, it->first, true);
    }

    const float u = duration > 0.0 ? float(elapsed / duration) : 1.0f;
    if (u >= 1.0f) {
        return AnimStep(player.to, player.clip, 1.0f, it->first, false);
    }
    const float phase = clamp01(u);
    const float out =
        player.from + (player.to - player.from) * player.clip->eased(phase);
    return AnimStep(out, player.clip, phase, it->first, true);
}

void Anim::touch(std::string_view key) {
    const auto it = m_players.find(key);
    if (it != m_players.end()) it->second.touched = now_seconds();
}

void Anim::set_target(std::string_view key, float target) {
    if (!m_live) return;
    const auto it = m_players.find(key);
    if (it == m_players.end() || !it->second.clip) return;
    Player& player = it->second;
    if (player.clip->is_css()) {
        const double now = now_seconds();
        const bool on = target >= 0.5f;
        player.to = target;
        player.touched = now;
        if (on != player.css_target_on && !player.css_always_on) {
            if (!on && player.active && m_event_cb) {
                anim::cancel_css_events(player.events, key, player.clip->id,
                                       now * 1000.0, m_event_cb);
            }
            player.css_target_on = on;
            player.from = player.out;
            if (on) {
                player.events = anim::CssEventTracker{};
                player.css_start = now;
                player.css_offset_ms = 0.0;
            }
        }
        player.active = player.css_always_on || player.css_target_on;
        player.looping = player.active &&
                         (player.css_loop || player.clip->css->spec.infinite);
        m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
        return;
    }
    if (target == player.to && !player.looping) {
        player.touched = now_seconds();
        return;
    }
    player.looping = false;
    retarget(player, target, now_seconds());
    wake_now();
}

void Anim::restart(std::string_view key) {
    if (!m_live) return;
    const auto it = m_players.find(key);
    if (it == m_players.end() || !it->second.clip) return;
    Player& player = it->second;
    const double now = now_seconds();
    player.touched = now;
    if (player.clip->is_css()) {
        player.css_start = now;
        player.css_offset_ms = 0.0;
        player.css_target_on = true;
        player.active = true;
        player.looping = player.css_loop || player.clip->css->spec.infinite;
        player.events = anim::CssEventTracker{};
    } else {
        player.start = now;
        player.end = now + double(player.clip->duration);
        player.phase = 0.0f;
        player.from = 0.0f;
        player.out = 0.0f;
        player.to = 1.0f;
        player.active = true;
    }
    m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
}

void Anim::toggle_target(std::string_view key) {
    set_target(key, target(key) >= 0.5f ? 0.0f : 1.0f);
}

void Anim::snap(std::string_view key, float target) {
    if (!m_live) return;
    const auto it = m_players.find(key);
    if (it == m_players.end() || !it->second.clip) return;
    Player& player = it->second;
    const double now = now_seconds();
    if (player.clip->is_css()) {
        player.from = target;
        player.to = target;
        player.out = target;
        player.phase = 1.0f;
        player.start = now;
        player.end = now;
        player.touched = now;
        player.css_target_on = target >= 0.5f;
        player.css_start = now;
        player.css_offset_ms = 0.0;
        player.active = player.css_target_on || player.css_always_on;
        player.looping = false;
        m_wake = m_wake == 0.0 ? now : std::min(m_wake, now);
        return;
    }
    player.from = target;
    player.to = target;
    player.out = target;
    player.phase = 1.0f;
    player.start = now;
    player.end = now;
    player.touched = now;
    player.looping = false;
    player.active = false;
}

float Anim::target(std::string_view key) const {
    const auto it = m_players.find(key);
    return it == m_players.end() ? 0.0f : it->second.to;
}

const anim::Clip* Anim::clip(std::string_view id) const {
    ensure_loaded();
    return m_library->find(id);
}

std::vector<const anim::Clip*> Anim::clips() const {
    ensure_loaded();
    return m_library->clips();
}

double Anim::now() const { return now_seconds(); }

void Anim::set_event_callback(std::function<void(const anim::CssEvent&)> cb) {
    m_event_cb = std::move(cb);
}

float Anim::mix(std::string_view clip_id, float from, float to, double start) const {
    return mix(std::string_view{}, clip_id, from, to, start);
}

float Anim::mix(std::string_view component, std::string_view clip_id, float from,
                float to, double start) const {
    if (!m_live) return to;
    const anim::Clip* found = clip(clip_id);
    if (!found || found->duration <= 0.0f) return to;
    if (!found->allows(component)) {
        reject(component, *found);
        return to;
    }

    const double elapsed = now_seconds() - start;
    if (found->is_css()) {
        const anim::CssPhase phase = anim::compute_css_phase(*found->css, elapsed * 1000.0);
        if (phase.finished && phase.applies) return to;
        if (!phase.applies) return from;
        return from + (to - from) * phase.progress;
    }
    if (elapsed >= double(found->duration)) return to;
    if (elapsed <= 0.0) return from;
    const float u = float(elapsed / double(found->duration));
    return from + (to - from) * found->eased(u);
}

bool Anim::poll_assets(bool force) {
    if (!m_live) return false;
    ensure_loaded();

    const double now = now_seconds();
    // Clip JSONs are assets edited by hand; a 1 s poll is plenty and keeps
    // file stats off the hot frame path.
    if (!force && now - m_last_poll < 1.0) return false;
    m_last_poll = now;
    if (!m_library->reload_if_changed()) return false;

    // Players point into the old clip table.
    m_players.clear();
    m_calls.clear();
    m_warned.clear();
    m_wake = 0.0;
    BAMBOO_INFO("anim: clips reloaded from disk");
    return true;
}

bool Anim::active() const {
    const double now = now_seconds();
    for (const auto& [key, player] : m_players) {
        (void)key;
        if (!player.clip) continue;
        if (player.clip->is_css()) {
            if (player.paint_only) continue;
            const anim::AnimationSpec spec = effective_css_spec(player);
            const double local = css_local_ms(player, now, spec);
            const anim::CssPhase phase = anim::compute_css_phase(spec, local);
            const bool requested = player.css_always_on || player.css_target_on;
            if (requested && phase.active && spec.play_state == anim::PlayState::Running) {
                return true;
            }
            continue;
        }
        // Paint-only players are sampled by the render pass; rebuilding for
        // them would move work from a repaint into the whole tree.
        if (player.active && !player.paint_only) return true;
    }
    return false;
}

void Anim::tick() {
    if (!m_live) {
        m_wake = 0.0;
        m_external_wake = 0.0;
        m_due = false;
        m_force_due = false;
        return;
    }
    const double now = now_seconds();
    // Due when the previous deadline elapsed or a state change asked for a
    // sample. Only due frames repaint/sample; everything else sleeps until
    // the earliest combined deadline below.
    const bool player_due = m_wake > 0.0 && now >= m_wake - 1e-6;
    const bool external_due = m_external_wake > 0.0 && now >= m_external_wake - 1e-6;
    if (external_due) m_external_wake = 0.0;
    m_due = m_force_due || player_due || external_due;
    m_force_due = false;
    m_wake = 0.0;
    auto schedule = [&](double at) {
        m_wake = m_wake == 0.0 ? at : std::min(m_wake, at);
    };
    for (auto it = m_players.begin(); it != m_players.end();) {
        Player& player = it->second;
        if (player.clip && player.clip->is_css()) {
            const anim::AnimationSpec spec = effective_css_spec(player);
            const double local = css_local_ms(player, now, spec);
            const anim::CssPhase phase = anim::compute_css_phase(spec, local);
            const bool requested = player.css_always_on || player.css_target_on;
            const bool running = spec.play_state == anim::PlayState::Running;
            player.active = requested && phase.active && running;
            player.phase = phase.progress;
            const bool loopish = spec.infinite || player.css_loop;
            player.looping = requested && loopish;
            const bool stale_paint_loop =
                player.looping && player.paint_only && now - player.touched > 0.05;
            if (player.active) {
                if (loopish) {
                    if (!stale_paint_loop) {
                        schedule(next_paint_deadline(now, player.paint_only, player.clip));
                    }
                } else {
                    schedule(next_paint_deadline(now, player.paint_only, player.clip));
                }
            }
            const double idle = player.looping ? 1.5 : 4.0;
            // Off-screen paint-only loops stay in the table with a stale
            // timestamp: they stop waking the host, and resume on the next
            // gate/target change instead of being reaped and lost.
            const bool reap = !player.paint_only && (!player.active || player.looping);
            if (reap && now - player.touched > idle) {
                it = m_players.erase(it);
                continue;
            }
            ++it;
            continue;
        }
        // A paint-only loop stops waking the host once its node stopped
        // referencing the key; otherwise a finished thinking indicator would
        // keep the idle loop repainting forever. The runtime may not drop it
        // immediately because hover/click players can be retargeted from node
        // keys after their last build.
        const bool stale_paint_loop =
            player.looping && player.paint_only && now - player.touched > 0.05;
        if (player.active) {
            if (player.looping) {
                if (!stale_paint_loop) schedule(next_paint_deadline(now, player.paint_only, player.clip));
            } else if (now >= player.end) {
                player.out = player.to;
                player.phase = 1.0f;
                player.active = false;
            } else if (player.paint_only) {
                schedule(next_paint_deadline(now, player.paint_only, player.clip));
            } else {
                // State clips are sampled by a rebuild; pace those too.
                schedule(now + kAnimFrameSeconds);
            }
        }
        // A component that stopped asking (its node is gone) must not keep a
        // player forever. A loop is cleaned faster: nobody is sampling it, and
        // it would otherwise keep rebuilding the host. Non-loop paint-only
        // players stay exempt: hover/click retarget them from node keys after
        // their last build, so reaping an idle one would swallow the trigger.
        const double idle = player.looping ? 1.5 : 4.0;
        const bool reap = !player.paint_only && (!player.active || player.looping);
        if (reap && now - player.touched > idle) {
            it = m_players.erase(it);
            continue;
        }
        ++it;
    }
    if (m_external_wake > 0.0) {
        m_wake = m_wake == 0.0 ? m_external_wake : std::min(m_wake, m_external_wake);
    }
}

} // namespace bamboo
