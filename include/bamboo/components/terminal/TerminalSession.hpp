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
#include <bamboo/components/terminal/TerminalTypes.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace bamboo::terminal {

struct SessionOptions {
    std::string shell{};
    std::string command{};
    std::string cwd{};
    std::vector<std::pair<std::string, std::string>> env{};
    int cols = 80;
    int rows = 24;
    int scrollback = 2000;
};

// A PTY + VT parser the host can own: build tasks, test runs, or a terminal
// that outlives the view. The view attaches with Props::session; closing the
// view never kills a host-owned session.
//
// The class is a pimpl on purpose: the parser and the POSIX PTY stay private
// to the component, and the public header is safe to include from app code.
class Session {
public:
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static std::shared_ptr<Session> spawn(const SessionOptions& options);

    [[nodiscard]] bool alive() const;
    [[nodiscard]] bool exited() const;
    [[nodiscard]] int exit_status() const;
    void write(std::string_view bytes);
    // Grid + PTY resize (the kernel sends SIGWINCH).
    void resize(int cols, int rows);
    // Everything on screen (and, optionally, the scrollback), with trailing
    // spaces trimmed and a newline per row.
    [[nodiscard]] std::string text(bool include_scrollback = true) const;

    // Raw PTY bytes, for logging a build. Runs on the UI thread inside the
    // component pump, like every other callback here.
    std::function<void(std::string_view)> on_output;
    std::function<void(int)> on_exit;

    struct Impl;
    [[nodiscard]] Impl& impl();
    [[nodiscard]] const Impl& impl() const;

private:
    explicit Session(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> m_impl;
};

} // namespace bamboo::terminal