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

#include <bamboo/component/manifest.hpp>

#include "../json/json.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo {
namespace {

using Json = json::Value;

std::string string_field(const Json& object, std::string_view key) {
    const Json* value = object.get(key);
    return value && value->kind == Json::Kind::String ? value->string : std::string{};
}

bool bool_field(const Json& object, std::string_view key, bool fallback) {
    const Json* value = object.get(key);
    return value && value->kind == Json::Kind::Bool ? value->boolean : fallback;
}

} // namespace

std::optional<Manifest> parse_manifest(std::string_view json, std::string* error) {
    auto parsed = json::parse(json, error);
    if (!parsed) return std::nullopt;

    const Json& root = *parsed;
    if (root.kind != Json::Kind::Object) {
        if (error) *error = "manifest must be a JSON object";
        return std::nullopt;
    }

    Manifest manifest;
    manifest.id = string_field(root, "id");
    if (manifest.id.empty()) {
        if (error) *error = "manifest is missing \"id\"";
        return std::nullopt;
    }
    manifest.name = string_field(root, "name");
    if (manifest.name.empty()) manifest.name = manifest.id;
    manifest.version = string_field(root, "version");
    if (manifest.version.empty()) manifest.version = "0.0.0";
    manifest.description = string_field(root, "description");
    manifest.entry = string_field(root, "entry");
    if (manifest.entry.empty()) manifest.entry = manifest.id;

    if (const Json* animations = root.get("animations")) {
        if (animations->kind != Json::Kind::Object) {
            if (error) *error = "\"animations\" must be an object";
            return std::nullopt;
        }
        for (const auto& [role, clip] : animations->object) {
            if (clip.kind != Json::Kind::String || clip.string.empty()) {
                if (error) *error = "animation \"" + role + "\" must name a clip id";
                return std::nullopt;
            }
            manifest.animations[role] = clip.string;
        }
    }

    if (const Json* props = root.get("props")) {
        if (props->kind != Json::Kind::Object) {
            if (error) *error = "\"props\" must be an object";
            return std::nullopt;
        }
        for (const auto& [key, spec_json] : props->object) {
            if (spec_json.kind != Json::Kind::Object) {
                if (error) *error = "prop \"" + key + "\" must be an object";
                return std::nullopt;
            }

            PropSpec spec;
            spec.key = key;
            const std::string type = string_field(spec_json, "type");
            const Json* default_value = spec_json.get("default");

            if (type.empty() || type == "string") {
                spec.type = PropType::String;
                if (default_value && default_value->kind == Json::Kind::String) {
                    spec.default_value = default_value->string;
                }
            } else if (type == "number") {
                spec.type = PropType::Number;
                if (default_value && default_value->kind == Json::Kind::Number) {
                    spec.default_value = default_value->number;
                } else {
                    spec.default_value = 0.0;
                }
            } else if (type == "boolean") {
                spec.type = PropType::Boolean;
                if (default_value && default_value->kind == Json::Kind::Bool) {
                    spec.default_value = default_value->boolean;
                } else {
                    spec.default_value = false;
                }
            } else {
                if (error) *error = "prop \"" + key + "\" has unknown type \"" + type + "\"";
                return std::nullopt;
            }

            spec.required = bool_field(spec_json, "required", false);
            manifest.props.push_back(std::move(spec));
        }
    }

    return manifest;
}

} // namespace bamboo
