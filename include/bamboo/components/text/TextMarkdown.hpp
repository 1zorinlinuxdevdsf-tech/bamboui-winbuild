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
#include <bamboo/ui/text_run.hpp>
#include <string_view>
#include <vector>

namespace bamboo::txt::markdown {

// Parses the inline markdown used by the text component. The returned runs
// keep the original order and only split where the style changes.
//
// Supported: **strong**, *emphasis*, ***both***, ~~strikethrough~~,
// `code`, [links](https://example.com), ![images](url), reference links,
// <autolinks>, bare URLs, backslash escapes, entities and hard breaks.
std::vector<TextRun> parse(std::string_view value,
                           FontWeight base_weight = FontWeight::Regular,
                           float base_weight_num = 0.0f);

} // namespace bamboo::txt::markdown
