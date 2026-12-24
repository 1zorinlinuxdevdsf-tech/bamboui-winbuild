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
#include <bamboo/components/select/SelectTypes.hpp>

#include <string>

namespace bamboo::select::logic {

SelectProps resolve(SelectProps props);

// What a row reports: its value, or its label when the value is empty.
std::string option_value(const menu::MenuItem& item);

// True when the row is the current option.
bool is_selected(const SelectProps& props, const menu::MenuItem& item);

} // namespace bamboo::select::logic
