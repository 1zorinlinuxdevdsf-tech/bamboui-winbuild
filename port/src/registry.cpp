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

#include <bamboo/port/registry.hpp>

#include <json/json.hpp>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace bamboo::port {
namespace {

using json::Value;

bool read_text(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

std::string string_field(const Value& value, std::string_view key, std::string fallback = {}) {
    const Value* field = value.get(key);
    if (field && field->kind == Value::Kind::String) return field->string;
    return fallback;
}

bool bool_field(const Value& value, std::string_view key, bool fallback = false) {
    const Value* field = value.get(key);
    if (field && field->kind == Value::Kind::Bool) return field->boolean;
    return fallback;
}

int int_field(const Value& value, std::string_view key, int fallback = 0) {
    const Value* field = value.get(key);
    if (field && field->kind == Value::Kind::Number) return static_cast<int>(field->number);
    return fallback;
}

std::string join_path(const std::string& dir, std::string_view name) {
    if (dir.empty()) return std::string(name);
    if (dir.back() == '/' || dir.back() == '\\') return dir + std::string(name);
    return dir + "/" + std::string(name);
}

} // namespace

std::optional<Registry> Registry::load(const std::string& dir, std::string* error) {
    auto fail = [&](const std::string& message) -> std::optional<Registry> {
        if (error) *error = message;
        return std::nullopt;
    };

    std::string text;
    if (!read_text(join_path(dir, "properties.json"), text)) {
        return fail("cannot read " + join_path(dir, "properties.json"));
    }

    auto doc = json::parse(text, error);
    if (!doc) return std::nullopt;

    Registry registry;

    const Value* properties = doc->get("properties");
    if (!properties || properties->kind != Value::Kind::Object) {
        return fail("properties.json: missing \"properties\" object");
    }

    for (const auto& [name, node] : properties->object) {
        PropEntry entry;
        entry.name = name;
        entry.id = int_field(node, "id");
        entry.type = string_field(node, "type", "keyword");
        entry.inherit = bool_field(node, "inherit");
        entry.text = bool_field(node, "text");

        if (const Value* element = node.get("element")) {
            entry.method = string_field(*element, "method");
            entry.arg = string_field(*element, "arg");
            entry.enum_name = string_field(*element, "enum");
            entry.special = string_field(*element, "special");
            entry.element_gap = string_field(*element, "gap");
        }
        if (const Value* component = node.get("component")) {
            entry.component_prop = string_field(*component, "prop");
            entry.component_gap = string_field(*component, "gap");
        }
        registry.m_properties.emplace(name, std::move(entry));
    }

    if (!read_text(join_path(dir, "values.json"), text)) {
        return fail("cannot read " + join_path(dir, "values.json"));
    }
    auto values = json::parse(text, error);
    if (!values) return std::nullopt;
    if (const Value* table = values->get("values")) {
        for (const auto& [prop, node] : table->object) {
            if (const Value* element = node.get("element")) {
                for (const auto& [css_value, member] : element->object) {
                    if (member.kind == Value::Kind::String) {
                        registry.m_values_element[prop][css_value] = member.string;
                    }
                }
            }
            if (const Value* component = node.get("component")) {
                for (const auto& [css_value, name] : component->object) {
                    if (name.kind == Value::Kind::String) {
                        registry.m_values_component[prop][css_value] = name.string;
                    }
                }
            }
        }
    }

    if (!read_text(join_path(dir, "tags.json"), text)) {
        return fail("cannot read " + join_path(dir, "tags.json"));
    }
    auto tags = json::parse(text, error);
    if (!tags) return std::nullopt;

    // ── HTML tags: one entry per tag, everything else hangs off it ────────
    const Value* tag_table = tags->get("tags");
    if (!tag_table || tag_table->kind != Value::Kind::Object) {
        return fail("tags.json: missing \"tags\" object");
    }
    for (const auto& [name, node] : tag_table->object) {
        if (node.kind != Value::Kind::Object) {
            return fail("tags.json: tag \"" + name + "\" must be an object");
        }

        TagEntry entry;
        entry.tag = name;
        if (const Value* roles = node.get("roles"); roles && roles->kind == Value::Kind::Array) {
            for (const Value& role : roles->array) {
                if (role.kind == Value::Kind::String) entry.roles.push_back(role.string);
            }
        }
        if (entry.roles.empty()) {
            return fail("tags.json: tag \"" + name + "\" declares no roles");
        }

        entry.component = string_field(node, "component");
        entry.content_prop = string_field(node, "content_prop");
        entry.empty_gap = string_field(node, "empty_gap");
        if (const Value* min_width = node.get("short_label_min_width");
            min_width && min_width->kind == Value::Kind::Number) {
            entry.short_label_min_width = static_cast<float>(min_width->number);
        }

        if (const Value* attrs = node.get("attrs"); attrs && attrs->kind == Value::Kind::Object) {
            for (const auto& [attr, prop] : attrs->object) {
                if (prop.kind == Value::Kind::String) entry.attrs.emplace_back(attr, prop.string);
            }
        }

        if (const Value* types = node.get("type_overrides");
            types && types->kind == Value::Kind::Object) {
            for (const auto& [type, spec] : types->object) {
                if (spec.kind != Value::Kind::Object) continue;
                TagEntry::TypeOverride override;
                override.component = string_field(spec, "component");
                override.content_prop = string_field(spec, "content_prop");
                override.content_attr = string_field(spec, "content_attr");
                override.fallback = string_field(spec, "fallback");
                if (!override.component.empty()) {
                    entry.type_overrides.emplace(type, std::move(override));
                }
            }
        }

        registry.m_tags.emplace(name, std::move(entry));
    }
    if (registry.m_tags.empty()) return fail("tags.json: no tags registered");

    // ── Inline markdown wrappers (strong -> **, a -> [label](href)) ───────
    if (const Value* markdown = tags->get("inline_markdown");
        markdown && markdown->kind == Value::Kind::Object) {
        for (const auto& [tag, node] : markdown->object) {
            if (node.kind != Value::Kind::Object) continue;
            MarkdownTag entry;
            entry.open = string_field(node, "open");
            entry.close = string_field(node, "close");
            entry.href_attr = string_field(node, "href_attr");
            registry.m_markdown.emplace(tag, std::move(entry));
        }
    }

    // ── Named entities: data, not a hardcoded switch in the parser ────────
    if (const Value* entities = tags->get("entities");
        entities && entities->kind == Value::Kind::Object) {
        for (const auto& [name, value] : entities->object) {
            if (value.kind == Value::Kind::String) registry.m_entities[name] = value.string;
        }
    }

    // ── List markers ("ul": "• ", "ol": "{n}. ") ──────────────────────────
    if (const Value* markers = tags->get("list_markers");
        markers && markers->kind == Value::Kind::Object) {
        for (const auto& [tag, marker] : markers->object) {
            if (marker.kind == Value::Kind::String) {
                registry.m_list_markers[tag] = marker.string;
            }
        }
    }

    return registry;
}

const PropEntry* Registry::prop(std::string_view name) const {
    const auto it = m_properties.find(name);
    return it == m_properties.end() ? nullptr : &it->second;
}

bool Registry::inheritable(std::string_view name) const {
    const PropEntry* entry = prop(name);
    return entry && entry->inherit;
}

const TagEntry* Registry::tag(std::string_view name) const {
    const auto it = m_tags.find(name);
    return it == m_tags.end() ? nullptr : &it->second;
}

bool Registry::is_block(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("block");
}

bool Registry::is_text_block(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("text_block");
}

bool Registry::is_inline(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("inline");
}

bool Registry::is_skipped(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("skip");
}

bool Registry::is_void(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("void");
}

bool Registry::is_raw_text(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("raw_text");
}

bool Registry::is_form_control(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("form_control");
}

bool Registry::is_image(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("image");
}

bool Registry::is_svg(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("svg");
}

bool Registry::is_page_box(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("page_box");
}

bool Registry::is_page_root(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("page_root");
}

bool Registry::is_line_break(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && entry->has_role("line_break");
}

const TagEntry* Registry::component_for(std::string_view name) const {
    const TagEntry* entry = tag(name);
    return entry != nullptr && !entry->component.empty() ? entry : nullptr;
}

std::string Registry::page_root_tag() const {
    for (const auto& [name, entry] : m_tags) {
        if (entry.has_role("page_root")) return name;
    }
    return {};
}

const MarkdownTag* Registry::markdown_for(std::string_view name) const {
    const auto it = m_markdown.find(name);
    return it == m_markdown.end() ? nullptr : &it->second;
}

std::string_view Registry::entity(std::string_view name) const {
    const auto it = m_entities.find(name);
    return it == m_entities.end() ? std::string_view{} : std::string_view(it->second);
}

std::string Registry::list_marker(std::string_view parent_tag, int index) const {
    const auto it = m_list_markers.find(parent_tag);
    if (it == m_list_markers.end()) return {};
    std::string out = it->second;
    if (const std::size_t at = out.find("{n}"); at != std::string::npos) {
        out.replace(at, 3, std::to_string(index));
    }
    return out;
}

std::string Registry::map_value(std::string_view prop, std::string_view css_value,
                                bool component) const {
    const auto& table = component ? m_values_component : m_values_element;
    const auto entry = table.find(prop);
    if (entry == table.end()) return {};
    const auto member = entry->second.find(css_value);
    return member == entry->second.end() ? std::string() : member->second;
}

} // namespace bamboo::port
