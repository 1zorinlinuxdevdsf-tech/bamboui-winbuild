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

// Real Linux/IBus backend over the IBus private D-Bus bus (GDBus via gio-2.0).
// Optional dependency: when BamboUI is built without gio-2.0 the class exists
// but available() is false and start() fails with a clear error. The public
// header deliberately hides all GIO types behind Impl.
class IbusImeBackend final : public ImeBackend {
public:
    IbusImeBackend();
    ~IbusImeBackend() override;

    [[nodiscard]] std::string_view name() const override { return "ibus"; }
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
    void set_wake_callback(WakeCallback callback) override;

    // Resolved bus address ("unix:path=...,guid=..."), empty before start.
    [[nodiscard]] std::string bus_address() const;
    // InputContext object path returned by CreateInputContext, empty if none.
    [[nodiscard]] std::string context_path() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace bamboo::ime
