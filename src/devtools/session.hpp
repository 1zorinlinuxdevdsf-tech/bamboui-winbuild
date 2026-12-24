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
// Internal transport access shared by the inspector logic and the devtools
// module that owns the socket.

#include <string>

namespace bamboo::devtools::detail {

// Sends one command line to the inspector window (picker state, selection).
void send_to_window(std::string line);

// Pops one command the window sent back, oldest first.
bool take_command(std::string& line);

} // namespace bamboo::devtools::detail
