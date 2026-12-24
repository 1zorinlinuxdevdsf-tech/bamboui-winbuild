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

#include "logic.hpp"

namespace bamboo::code_editor::logic::autopairing::brackets {

std::vector<AutopairRule> rules() {
    return {
        {"(", ")"},
        {"[", "]"},
        {"{", "}"},
        // Fullwidth and CJK brackets (UTF-8 bytes).
        {"\xEF\xBC\x88", "\xEF\xBC\x89"},
        {"\xEF\xBC\xBB", "\xEF\xBC\xBD"},
        {"\xEF\xBD\x9B", "\xEF\xBD\x9D"},
        {"\xE3\x80\x90", "\xE3\x80\x91"},
        {"\xE3\x80\x8A", "\xE3\x80\x8B"},
        {"\xE3\x80\x88", "\xE3\x80\x89"},
        {"\xE3\x80\x8C", "\xE3\x80\x8D"},
        {"\xE3\x80\x8E", "\xE3\x80\x8F"},
        {"\xE3\x80\x94", "\xE3\x80\x95"},
    };
}

} // namespace bamboo::code_editor::logic::autopairing::brackets