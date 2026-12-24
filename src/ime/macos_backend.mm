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

#include <bamboo/ime/ImeBackend.hpp>

#if defined(__APPLE__)
#import <Cocoa/Cocoa.h>
#include <string>
#include <vector>

namespace bamboo::ime {

// macOS NSTextInputClient backend. AppKit drives IME through the responder
// chain: the NSView that owns keyboard focus must implement NSTextInputClient
// (setMarkedText:selectedRange:replacementRange:, insertText:replacementRange:,
// firstRectForCharacterRange:actualRange:) and forward keyDown: through
// interpretKeyEvents:. This backend attaches the host NSView to the current
// NSTextInputContext and lets the host view call push_preedit/push_commit from
// its NSTextInputClient methods. UNTESTED on this Linux host; compiled only on
// macOS builds (see docs/en/guides/input-ime.md for the honest matrix).
class MacosImeBackend final : public ImeBackend {
public:
    ~MacosImeBackend() override { stop(); }
    [[nodiscard]] std::string_view name() const override { return "macos"; }
    [[nodiscard]] bool available() const override { return true; }
    bool start(const ImeConfig&, const ImeHostContext& host, std::string* error) override {
        m_view = (__bridge NSView*)host.ns_view;
        if (!m_view) {
            if (error) *error = "macOS IME requires an NSView (host.ns_view)";
            return false;
        }
        [m_view setPostsFrameChangedNotifications:YES];
        m_started = true;
        m_state = ImeBackendState::Active;
        m_caps.preedit = true;
        m_caps.commit = true;
        m_caps.cursor_rect = true;
        m_caps.focus = true;
        m_caps.delete_surrounding = true;
        return true;
    }
    void stop() override {
        m_view = nil;
        m_started = false;
        m_state = ImeBackendState::Stopped;
    }
    [[nodiscard]] bool started() const override { return m_started; }
    [[nodiscard]] ImeBackendState state() const override { return m_state; }
    [[nodiscard]] ImeCapabilities capabilities() const override { return m_caps; }
    void focus_in() override {}
    void focus_out() override {}
    void reset() override {
        if (m_view) {
            NSTextInputContext* ctx = [m_view inputContext];
            if (ctx) [ctx discardMarkedText];
        }
    }
    bool process_key_event(const ImeKeyEvent&) override { return false; }
    void set_cursor_rect(const ImeRect& rect) override { m_rect = rect; }
    void set_surrounding_text(const ImeSurroundingText& text) override {
        m_surrounding = text;
    }
    void set_capabilities(const ImeCapabilities& capabilities) override {
        m_caps = capabilities;
    }
    void poll(std::vector<ImeEvent>& out) override {
        out.insert(out.end(), std::make_move_iterator(m_events.begin()),
                   std::make_move_iterator(m_events.end()));
        m_events.clear();
    }
    void push_commit(std::string text) {
        if (!text.empty()) m_events.push_back(ImeEvent::commit(std::move(text)));
    }
    void push_preedit(std::string text, uint32_t cursor) {
        ImePreedit p;
        p.text = std::move(text);
        p.cursor = cursor;
        m_events.push_back(ImeEvent::preedit_update(std::move(p)));
    }

private:
    NSView* m_view = nil;
    bool m_started = false;
    ImeBackendState m_state = ImeBackendState::Stopped;
    ImeCapabilities m_caps{};
    ImeRect m_rect{};
    ImeSurroundingText m_surrounding{};
    std::vector<ImeEvent> m_events{};
};

std::unique_ptr<ImeBackend> make_macos_backend() {
    return std::make_unique<MacosImeBackend>();
}

} // namespace bamboo::ime
#else
namespace bamboo::ime {
std::unique_ptr<ImeBackend> make_macos_backend() { return nullptr; }
} // namespace bamboo::ime
#endif
