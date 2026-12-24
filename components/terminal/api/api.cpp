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

#include <bamboo/components/terminal/TerminalApi.hpp>

#include <bamboo/component/entry.hpp>
#include <bamboo/core/app.hpp>

#include "../logic/session/TerminalSession.hpp"
#include "../syntax/syntax.hpp"
#include "../ui/ui.hpp"

namespace {

using namespace bamboo;

Element build_terminal(Ui& ui, const Props& props) {
    return terminal::ui::build(ui, terminal::syntax::from_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(terminal, build_terminal)

namespace bamboo::terminal {

Element build(Ui& ui, const Props& props) { return ui::build(ui, props); }

bool write(Ui& ui, std::string_view name, std::string_view bytes) {
    (void)ui;
    const auto session = find_session(name);
    if (!session || !session->alive()) return false;
    session->write(bytes);
    return true;
}

bool resize(Ui& ui, std::string_view name, int cols, int rows) {
    (void)ui;
    const auto session = find_session(name);
    if (!session) return false;
    session->resize(cols, rows);
    return true;
}

void close(std::string_view name) { erase_session(name); }

std::string screen_text(std::string_view name, bool scrollback) {
    const auto session = find_session(name);
    return session ? session->text(scrollback) : std::string{};
}

std::string selected_text(std::string_view name) {
    const auto session = find_session(name);
    return session ? terminal::selected_text(session->impl()) : std::string{};
}

std::shared_ptr<Session> session(std::string_view name) { return find_session(name); }

} // namespace bamboo::terminal
