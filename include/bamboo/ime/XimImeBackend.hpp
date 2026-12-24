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

#include <memory>

namespace bamboo::ime {

// XIM fallback for X11. XIM is event-driven (XFilterEvent/Xutf8LookupString on
// the window's XEvent stream); GLFW owns its X11 event loop and does not give
// the host events before dispatching them. This backend therefore prepares the
// XIM input context (XOpenIM/XCreateIC) and forwards focus/cursor/reset, but
// its availability is false for "auto" unless XIM is explicitly forced, and
// key filtering requires the host to feed XEvent::filter_event(). Documented in
// docs/en/guides/input-ime.md as a prepared fallback, not an automatic path.
class XimImeBackend final : public ImeBackend {
public:
    XimImeBackend();
    ~XimImeBackend() override;

    [[nodiscard]] std::string_view name() const override { return "xim"; }
    [[nodiscard]] bool available() const override;
    bool start(const ImeConfig& config, const ImeHostContext& host,
               std::string* error) override;
    void stop() override;
    [[nodiscard]] bool started() const override;
    [[nodiscard]] ImeBackendState state() const override;
    [[nodiscard]] ImeCapabilities capabilities() const override;

    void focus_in() override;
    void focus_out() override;
    void reset() override;
    bool process_key_event(const ImeKeyEvent& event) override;
    void set_cursor_rect(const ImeRect& rect) override;
    void set_surrounding_text(const ImeSurroundingText& text) override;
    void set_capabilities(const ImeCapabilities& capabilities) override;
    void poll(std::vector<ImeEvent>& out) override;

    // Optional host hook: call before GLFW handles an XEvent. Returns true if
    // XIM consumed it. Without this hook key filtering is unavailable.
    bool filter_x11_event(void* x11_event);
    // Looks up committed UTF-8 text from a filtered XKeyEvent when XIM owns it.
    bool lookup_utf8(void* x11_event, std::string& out);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace bamboo::ime
