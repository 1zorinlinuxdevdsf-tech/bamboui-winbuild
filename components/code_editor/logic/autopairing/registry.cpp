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

#include "registry.hpp"

#include "brackets/logic.hpp"
#include "comment/logic.hpp"
#include "markdown/logic.hpp"
#include "quotes/logic.hpp"

#include <utility>

namespace bamboo::code_editor::logic::autopairing {

std::vector<AutopairRule> default_autopair_rules() {
    std::vector<AutopairRule> out;
    const auto append = [&out](std::vector<AutopairRule> rules) {
        out.insert(out.end(), std::make_move_iterator(rules.begin()),
                   std::make_move_iterator(rules.end()));
    };
    append(brackets::rules());
    append(quotes::rules());
    append(markdown::rules());
    append(comment::rules());
    // Tags are dynamic (see tags/logic.cpp) and handled by the engine
    // directly, so they contribute no static rules here.
    return out;
}

} // namespace bamboo::code_editor::logic::autopairing