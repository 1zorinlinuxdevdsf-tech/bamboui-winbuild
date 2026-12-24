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
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

enum class PropType { String, Number, Boolean };

// One entry of the component's `props` schema in data/component.json.
struct PropSpec {
    std::string key;
    PropType type = PropType::String;
    Props::Value default_value{};
    bool required = false;
};

// data/component.json, parsed. This is the only thing the core knows about a
// component: its identity and the shape of the data it accepts.
struct Manifest {
    std::string id;
    std::string name;
    std::string version;
    std::string description;
    std::string entry;
    std::vector<PropSpec> props;
    // Role → clip id ("state", "hover", "press", ...). The manifest is the
    // binding: which animation a component plays is data, not code.
    std::map<std::string, std::string, std::less<>> animations;
};

// Parses a manifest. Returns nullopt on malformed JSON or missing `id`, and
// writes a human-readable reason into `error` when provided.
std::optional<Manifest> parse_manifest(std::string_view json, std::string* error = nullptr);

} // namespace bamboo
