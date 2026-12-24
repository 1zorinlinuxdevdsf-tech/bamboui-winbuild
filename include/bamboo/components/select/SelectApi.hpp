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
#include <bamboo/component/props.hpp>
#include <bamboo/components/select/SelectTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>

namespace bamboo {
class Ui;
} // namespace bamboo

namespace bamboo::select {

// The open flag lives in the host's state under this key, so it survives a
// rebuild (and a hot reload) without the caller tracking it.
std::string open_key(const SelectProps& props);

// Builds the trigger and, while open, the menu panel below it.
Element build(Ui& ui, const SelectProps& props);

// Closes the panel from anywhere, for example a global shortcut.
void close(Ui& ui, const SelectProps& props);

// Generic Props form used by ComponentRegistry: the trigger comes from the
// manifest, but options are typed C++ data, so a registry-built select opens an
// empty panel.
Props to_props(const SelectProps& props);

} // namespace bamboo::select
