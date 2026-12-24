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

#include <bamboo/ime/FakeImeBackend.hpp>

#include <utility>

namespace bamboo::ime {

FakeImeBackend::FakeImeBackend(ImeConfig config) : m_config(std::move(config)) {
    m_capabilities.preedit = true;
    m_capabilities.commit = true;
    m_capabilities.surrounding_text = true;
    m_capabilities.cursor_rect = true;
    m_capabilities.delete_surrounding = true;
    m_capabilities.forward_key = true;
    m_capabilities.candidates = true;
    m_capabilities.focus = true;
}

bool FakeImeBackend::start(const ImeConfig& config, const ImeHostContext& host,
                           std::string* error) {
    (void)error;
    m_config = config;
    m_host = host;
    m_started = true;
    m_state = ImeBackendState::Active;
    return true;
}

void FakeImeBackend::stop() {
    m_started = false;
    m_state = ImeBackendState::Stopped;
    m_events.clear();
}

void FakeImeBackend::focus_in() { ++m_focus_in_count; }
void FakeImeBackend::focus_out() { ++m_focus_out_count; }
void FakeImeBackend::reset() { ++m_reset_count; }

bool FakeImeBackend::process_key_event(const ImeKeyEvent& event) {
    m_key_events.push_back(event);
    if (m_key_results.empty()) return m_default_handled;
    const bool result = m_key_results.front();
    m_key_results.pop_front();
    return result;
}

void FakeImeBackend::set_cursor_rect(const ImeRect& rect) { m_cursor_rect = rect; }

void FakeImeBackend::set_surrounding_text(const ImeSurroundingText& text) {
    m_surrounding = text;
}

void FakeImeBackend::set_capabilities(const ImeCapabilities& capabilities) {
    m_capabilities = capabilities;
}

void FakeImeBackend::poll(std::vector<ImeEvent>& out) {
    ++m_poll_calls;
    out.insert(out.end(), std::make_move_iterator(m_events.begin()),
               std::make_move_iterator(m_events.end()));
    m_events.clear();
}

void FakeImeBackend::set_wake_callback(WakeCallback callback) {
    m_wake = std::move(callback);
}

void FakeImeBackend::queue_event(ImeEvent event) {
    m_events.push_back(std::move(event));
    if (m_wake) m_wake();
}

void FakeImeBackend::emit_preedit(std::string text, uint32_t cursor, bool visible) {
    ImePreedit preedit;
    preedit.text = std::move(text);
    preedit.cursor = cursor;
    preedit.visible = visible;
    if (!visible || preedit.text.empty()) {
        queue_event(ImeEvent::preedit_clear());
    } else {
        queue_event(ImeEvent::preedit_update(std::move(preedit)));
    }
}

void FakeImeBackend::emit_preedit_with_selection(std::string text, uint32_t cursor,
                                                 uint32_t sel_start, uint32_t sel_end,
                                                 bool visible) {
    ImePreedit preedit;
    preedit.text = std::move(text);
    preedit.cursor = cursor;
    preedit.has_selection = true;
    preedit.selection_start = sel_start;
    preedit.selection_end = sel_end;
    preedit.visible = visible;
    queue_event(ImeEvent::preedit_update(std::move(preedit)));
}

void FakeImeBackend::emit_preedit_clear() { queue_event(ImeEvent::preedit_clear()); }

void FakeImeBackend::emit_commit(std::string text) {
    queue_event(ImeEvent::commit(std::move(text)));
}

void FakeImeBackend::emit_delete_surrounding(int offset_chars, int n_chars) {
    queue_event(ImeEvent::delete_surrounding(offset_chars, n_chars));
}

void FakeImeBackend::emit_forward_key(uint32_t keyval, uint32_t keycode, uint32_t state) {
    queue_event(ImeEvent::forward_key(keyval, keycode, state));
}

void FakeImeBackend::emit_reset() { queue_event(ImeEvent::reset_event()); }

void FakeImeBackend::emit_candidates(ImeCandidateList list) {
    queue_event(ImeEvent::candidates_update(std::move(list)));
}

void FakeImeBackend::emit_candidates_clear() {
    queue_event(ImeEvent::candidates_clear());
}

namespace {

// Always-available no-op backend used when IME is disabled/unavailable.
class NoneImeBackend final : public ImeBackend {
public:
    [[nodiscard]] std::string_view name() const override { return "none"; }
    [[nodiscard]] bool available() const override { return true; }
    bool start(const ImeConfig& config, const ImeHostContext& host,
               std::string* error) override {
        (void)config;
        (void)host;
        (void)error;
        m_started = true;
        m_state = ImeBackendState::Active;
        return true;
    }
    void stop() override {
        m_started = false;
        m_state = ImeBackendState::Stopped;
    }
    [[nodiscard]] bool started() const override { return m_started; }
    [[nodiscard]] ImeBackendState state() const override { return m_state; }
    [[nodiscard]] ImeCapabilities capabilities() const override { return {}; }
    void focus_in() override {}
    void focus_out() override {}
    void reset() override {}
    bool process_key_event(const ImeKeyEvent&) override { return false; }
    void set_cursor_rect(const ImeRect&) override {}
    void set_surrounding_text(const ImeSurroundingText&) override {}
    void set_capabilities(const ImeCapabilities&) override {}
    void poll(std::vector<ImeEvent>&) override {}

private:
    bool m_started = false;
    ImeBackendState m_state = ImeBackendState::Stopped;
};

} // namespace

std::unique_ptr<ImeBackend> make_none_backend() {
    return std::make_unique<NoneImeBackend>();
}

std::unique_ptr<ImeBackend> make_fake_backend(const ImeConfig& config) {
    return std::make_unique<FakeImeBackend>(config);
}

} // namespace bamboo::ime
