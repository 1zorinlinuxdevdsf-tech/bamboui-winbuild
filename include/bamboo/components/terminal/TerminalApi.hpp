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
#include <bamboo/components/terminal/TerminalSession.hpp>
#include <bamboo/components/terminal/TerminalTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {

class Ui;

namespace terminal {

// Builds the terminal view. The component id is "terminal"; this helper is the
// typed shorthand for ui.components().create("terminal", ui, ...).
Element build(Ui& ui, const Props& props);

// Session control by the name passed in Props::name. Safe to call when the
// terminal is not currently visible (the registry survives rebuilds).
bool write(Ui& ui, std::string_view name, std::string_view bytes);
bool resize(Ui& ui, std::string_view name, int cols, int rows);
void close(std::string_view name);
[[nodiscard]] std::string screen_text(std::string_view name, bool scrollback = false);
[[nodiscard]] std::string selected_text(std::string_view name);

// The live session behind a name, or null. Lets a host log a build's output or
// attach the same process to a second view.
[[nodiscard]] std::shared_ptr<Session> session(std::string_view name);

} // namespace terminal
} // namespace bamboo