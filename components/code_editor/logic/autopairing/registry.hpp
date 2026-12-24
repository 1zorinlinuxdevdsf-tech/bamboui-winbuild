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

#include "autopairing.hpp"

#include <vector>

namespace bamboo::code_editor::logic::autopairing {

// The built-in rule table every editor starts from: one folder per pair
// type under logic/autopairing/ (brackets, quotes, markdown, comment),
// aggregated here like the decorations registry. Dynamic tag closing
// lives in tags/ and is consulted by the engine directly.
std::vector<AutopairRule> default_autopair_rules();

} // namespace bamboo::code_editor::logic::autopairing