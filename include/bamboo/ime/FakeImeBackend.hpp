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

#include <bamboo/ime/ImeBackend.hpp>

#include <deque>
#include <string>
#include <vector>

namespace bamboo::ime {

// Deterministic in-process backend for tests and headless demos. It records
// every call made by ImeService and lets tests enqueue events/results.
class FakeImeBackend final : public ImeBackend {
public:
    explicit FakeImeBackend(ImeConfig config = ImeConfig::defaults());

    [[nodiscard]] std::string_view name() const override { return "fake"; }
    [[nodiscard]] bool available() const override { return true; }
    bool start(const ImeConfig& config, const ImeHostContext& host,
               std::string* error) override;
    void stop() override;
    [[nodiscard]] bool started() const override { return m_started; }
    [[nodiscard]] ImeBackendState state() const override { return m_state; }
    [[nodiscard]] ImeCapabilities capabilities() const override { return m_capabilities; }

    void focus_in() override;
    void focus_out() override;
    void reset() override;
    bool process_key_event(const ImeKeyEvent& event) override;
    void set_cursor_rect(const ImeRect& rect) override;
    void set_surrounding_text(const ImeSurroundingText& text) override;
    void set_capabilities(const ImeCapabilities& capabilities) override;
    void poll(std::vector<ImeEvent>& out) override;
    void set_wake_callback(WakeCallback callback) override;

    // ── Test control ──────────────────────────────────────────────────────────
    void queue_event(ImeEvent event);
    void emit_preedit(std::string text, uint32_t cursor = 0, bool visible = true);
    void emit_preedit_with_selection(std::string text, uint32_t cursor,
                                     uint32_t sel_start, uint32_t sel_end,
                                     bool visible = true);
    void emit_preedit_clear();
    void emit_commit(std::string text);
    void emit_delete_surrounding(int offset_chars, int n_chars);
    void emit_forward_key(uint32_t keyval, uint32_t keycode, uint32_t state);
    void emit_reset();
    void emit_candidates(ImeCandidateList list);
    void emit_candidates_clear();

    void set_default_key_handled(bool handled) { m_default_handled = handled; }
    void enqueue_key_result(bool handled) { m_key_results.push_back(handled); }
    void set_capabilities_for_test(const ImeCapabilities& caps) {
        m_capabilities = caps;
    }

    [[nodiscard]] const std::vector<ImeKeyEvent>& key_events() const { return m_key_events; }
    [[nodiscard]] int focus_in_count() const { return m_focus_in_count; }
    [[nodiscard]] int focus_out_count() const { return m_focus_out_count; }
    [[nodiscard]] int reset_count() const { return m_reset_count; }
    [[nodiscard]] const ImeRect& last_cursor_rect() const { return m_cursor_rect; }
    [[nodiscard]] const ImeSurroundingText& last_surrounding_text() const {
        return m_surrounding;
    }
    [[nodiscard]] const ImeHostContext& host_context() const { return m_host; }
    [[nodiscard]] const ImeConfig& config() const { return m_config; }
    [[nodiscard]] int poll_calls() const { return m_poll_calls; }

private:
    ImeConfig m_config{};
    ImeHostContext m_host{};
    bool m_started = false;
    ImeBackendState m_state = ImeBackendState::Stopped;
    ImeCapabilities m_capabilities{};
    bool m_default_handled = false;
    std::deque<bool> m_key_results{};
    std::vector<ImeKeyEvent> m_key_events{};
    ImeRect m_cursor_rect{};
    ImeSurroundingText m_surrounding{};
    int m_focus_in_count = 0;
    int m_focus_out_count = 0;
    int m_reset_count = 0;
    int m_poll_calls = 0;
    std::vector<ImeEvent> m_events{};
    WakeCallback m_wake{};
};

} // namespace bamboo::ime
