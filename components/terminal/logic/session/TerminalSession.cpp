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

#include "TerminalSession.hpp"

#include <bamboo/core/app.hpp>

#include <algorithm>
#include <map>

namespace bamboo::terminal {

namespace {

std::map<std::string, std::shared_ptr<Session>, std::less<>>& registry() {
    static std::map<std::string, std::shared_ptr<Session>, std::less<>> sessions;
    return sessions;
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp == 0) cp = ' ';
    if (cp < 0x80) {
        out.push_back(char(cp));
    } else if (cp < 0x800) {
        out.push_back(char(0xC0 | (cp >> 6)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(char(0xE0 | (cp >> 12)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (cp >> 18)));
        out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(char(0x80 | (cp & 0x3F)));
    }
}

std::string row_text(const Session::Impl& impl, int row, int first, int last) {
    const auto grid = impl.parser.grid();
    const int cols = impl.parser.cols();
    const int rows = impl.parser.rows();
    if (rows <= 0 || cols <= 0) return {};
    row = std::clamp(row, 0, rows - 1);
    first = std::clamp(first, 0, cols);
    last = std::clamp(last, 0, cols);
    std::string line;
    for (int c = first; c < last; ++c) {
        const Cell& cell = grid[size_t(row * cols + c)];
        if (cell.cont) continue;
        append_utf8(line, cell.ch);
        for (int e = 0; e < cell.extra_count; ++e) append_utf8(line, cell.extra[e]);
    }
    while (!line.empty() && line.back() == ' ') line.pop_back();
    return line;
}

} // namespace

Session::Session(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

Session::~Session() = default;

std::shared_ptr<Session> Session::spawn(const SessionOptions& options) {
    const int cols = std::max(1, options.cols);
    const int rows = std::max(1, options.rows);
    auto impl = std::make_unique<Impl>(cols, rows, options.scrollback);
    auto session = std::shared_ptr<Session>(new Session(std::move(impl)));
    Session::Impl& state = session->impl();
    state.scrollback_limit = options.scrollback;
    state.alive = state.pty.spawn(options.shell, options.cwd, cols, rows,
                                  options.command, options.env);
    state.exited = !state.alive;
    if (!state.alive) {
        state.parser.feed("\x1b[31mNo se pudo abrir el PTY\x1b[0m\r\n");
        state.exit_status = 127;
    }
    return session;
}

Session::Impl& Session::impl() { return *m_impl; }
const Session::Impl& Session::impl() const { return *m_impl; }

bool Session::alive() const { return m_impl->alive && !m_impl->exited; }
bool Session::exited() const { return m_impl->exited; }
int Session::exit_status() const { return m_impl->exit_status; }

void Session::write(std::string_view bytes) {
    if (!m_impl->pty.is_open()) return;
    m_impl->pty.write(bytes);
}

void Session::resize(int cols, int rows) { resize_session(*m_impl, cols, rows); }

std::string Session::text(bool include_scrollback) const {
    return all_text(*m_impl, include_scrollback);
}

void resize_session(Session::Impl& impl, int cols, int rows) {
    if (cols <= 0 || rows <= 0) return;
    if (cols == impl.cols && rows == impl.rows) return;
    impl.cols = cols;
    impl.rows = rows;
    impl.parser.resize(rows, cols);
    impl.pty.resize(cols, rows);
    // A resize re-wraps the emulator's screen: a selection in old cell
    // coordinates no longer means anything.
    selection_clear(impl);
}

void flush_input(Session::Impl& impl) {
    const std::string bytes = impl.parser.read_output();
    if (!bytes.empty()) impl.pty.write(bytes);
}

std::shared_ptr<Session> session_for(Ui& ui, const Props& props) {
    auto& sessions = registry();
    if (props.session) {
        sessions[props.name] = props.session;
        Session::Impl& impl = props.session->impl();
        impl.parser.set_palette(props.palette);
        impl.parser.set_scrollback_limit(props.scrollback);
        impl.view_on_title = props.on_title;
        impl.view_on_bell = props.on_bell;
        impl.view_on_exit = props.on_exit;
        return props.session;
    }

    if (const auto it = sessions.find(props.name); it != sessions.end()) {
        Session::Impl& impl = it->second->impl();
        impl.parser.set_palette(props.palette);
        impl.parser.set_scrollback_limit(props.scrollback);
        impl.view_on_title = props.on_title;
        impl.view_on_bell = props.on_bell;
        impl.view_on_exit = props.on_exit;
        return it->second;
    }

    SessionOptions options;
    options.shell = props.shell;
    options.command = props.command;
    options.cwd = props.cwd;
    options.env = props.env;
    options.cols = props.cols > 0 ? props.cols : 80;
    options.rows = props.rows > 0 ? props.rows : 24;
    options.scrollback = props.scrollback;
    auto session = Session::spawn(options);
    Session::Impl& impl = session->impl();
    impl.parser.set_palette(props.palette);
    impl.view_on_title = props.on_title;
    impl.view_on_bell = props.on_bell;
    impl.view_on_exit = props.on_exit;
    sessions[props.name] = session;
    return session;
}

std::shared_ptr<Session> find_session(std::string_view name) {
    auto& sessions = registry();
    const auto it = sessions.find(std::string(name));
    return it == sessions.end() ? nullptr : it->second;
}

void erase_session(std::string_view name) {
    auto& sessions = registry();
    const auto it = sessions.find(std::string(name));
    if (it == sessions.end()) return;
    it->second->impl().exited = true;
    it->second->impl().pty.close();
    sessions.erase(it);
}

namespace {

void pump_tick(Ui& ui, const std::shared_ptr<Session>& session) {
    Session::Impl& state = session->impl();
    if (state.exited) return;

    state.pty.flush_writes();
    std::string data;
    const bool open = state.pty.read_available(data);
    if (!data.empty()) {
        state.parser.feed(data);
        if (session->on_output) session->on_output(data);
    }

    if (state.parser.title() != state.last_title) {
        state.last_title = state.parser.title();
        state.title = state.last_title;
        if (state.view_on_title) state.view_on_title(state.title);
    }
    if (state.parser.consume_bell() && state.view_on_bell) state.view_on_bell();

    if (!open && !state.exited) {
        int status = 0;
        state.pty.poll_exit(status);
        state.exited = true;
        state.exit_status = status;
        state.parser.feed("\r\n\x1b[2m[proceso terminado]\x1b[0m\r\n");
        if (state.view_on_exit) state.view_on_exit(status);
        if (session->on_exit) session->on_exit(status);
    }

    if (!data.empty() || state.exited) ui.request_repaint();
}

// Owns one timer chain. When the host clears scheduled callbacks (hot reload,
// app shutdown) the queued lambdas are destroyed; this destructor tells the
// session that no ticker is alive, so the rebuilt view can start a new chain.
struct PumpState {
    Session::Impl* impl = nullptr;
    uint64_t generation = 0;

    ~PumpState() {
        if (impl && impl->pump_generation == generation) impl->pump_active = false;
    }
};

void schedule_tick(Ui& ui, const std::shared_ptr<Session>& session,
                   const std::shared_ptr<PumpState>& state) {
    ui.schedule_after(1.0f / 60.0f, [&ui, session, state]() {
        if (!state->impl || state->impl->pump_generation != state->generation) return;
        pump_tick(ui, session);
        if (!state->impl->exited) schedule_tick(ui, session, state);
    });
}

} // namespace

void ensure_pump(Ui& ui, const std::shared_ptr<Session>& session) {
    if (!session) return;
    Session::Impl& impl = session->impl();
    if (impl.pump_active || impl.exited) return;
    impl.pump_active = true;
    const uint64_t generation = ++impl.pump_generation;
    auto state = std::make_shared<PumpState>(PumpState{&impl, generation});
    schedule_tick(ui, session, state);
}

void selection_start(Session::Impl& impl, int row, int col) {
    impl.selecting = true;
    impl.anchor_row = row;
    impl.anchor_col = col;
    impl.focus_row = row;
    impl.focus_col = col;
}

void selection_extend(Session::Impl& impl, int row, int col) {
    if (!impl.selecting) return;
    impl.focus_row = row;
    impl.focus_col = col;
}

void selection_end(Session::Impl& impl) { impl.selecting = false; }
void selection_clear(Session::Impl& impl) {
    impl.selecting = false;
    impl.anchor_row = impl.focus_row = 0;
    impl.anchor_col = impl.focus_col = 0;
}

bool selection_range(const Session::Impl& impl, int row, int& start_col, int& end_col) {
    if (impl.anchor_row == impl.focus_row && impl.anchor_col == impl.focus_col) return false;
    const int first_row = std::min(impl.anchor_row, impl.focus_row);
    const int last_row = std::max(impl.anchor_row, impl.focus_row);
    if (row < first_row || row > last_row) return false;
    const bool forward = impl.anchor_row < impl.focus_row ||
                         (impl.anchor_row == impl.focus_row && impl.anchor_col <= impl.focus_col);
    const int from_col = forward ? (row == impl.anchor_row ? impl.anchor_col : 0)
                                 : (row == impl.focus_row ? impl.focus_col : 0);
    const int to_col = forward ? (row == impl.focus_row ? impl.focus_col : impl.parser.cols())
                               : (row == impl.anchor_row ? impl.anchor_col : impl.parser.cols());
    start_col = std::min(from_col, to_col);
    end_col = std::max(from_col, to_col);
    return start_col < end_col;
}

std::string selected_text(const Session::Impl& impl) {
    if (impl.anchor_row == impl.focus_row && impl.anchor_col == impl.focus_col) return {};
    const int first_row = std::min(impl.anchor_row, impl.focus_row);
    const int last_row = std::max(impl.anchor_row, impl.focus_row);
    std::string out;
    for (int row = first_row; row <= last_row; ++row) {
        int first = 0, last = impl.parser.cols();
        if (selection_range(impl, row, first, last)) {
            out += row_text(impl, row, first, last);
        }
        if (row != last_row) out += '\n';
    }
    return out;
}

std::string all_text(const Session::Impl& impl, bool scrollback) {
    return impl.parser.screen_text(scrollback);
}

} // namespace bamboo::terminal