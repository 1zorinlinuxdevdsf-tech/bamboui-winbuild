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

#include <bamboo/component/registry.hpp>

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/log.hpp>


#include <utility>

namespace bamboo {

namespace {

// A named text input publishes what the user types under `name` in Ui state.
// The core keeps the actual buffer on the node (keyed by `name::text` for
// multiline inputs), so hosts only ever need to read the plain state key.
// Existing handlers (the color picker parses its hex field) still run.
void bind_named_edit(Frame& frame, NodeId id, const std::string& name, Ui& ui,
                     bool& found) {
    Node& node = frame.node(id);
    if (node.editable &&
        (node.key == name || node.key.rfind(name + "::", 0) == 0)) {
        found = true;
        auto previous = std::move(node.on_text_change);
        node.on_text_change = [name, &ui, previous = std::move(previous)](
                                  const std::string& text) mutable {
            ui.state().set_string(name, text);
            if (previous) previous(text);
        };
    }
    for (const NodeId child : node.children) {
        bind_named_edit(frame, child, name, ui, found);
    }
}

} // namespace

bool ComponentRegistry::install(std::string_view id, std::string_view manifest_json,
                                 EntryFn entry) {
    auto [it, inserted] = m_components.try_emplace(std::string(id));
    if (!inserted) {
        BAMBOO_WARN("component '%s' is already registered; skipping", std::string(id).c_str());
        return false;
    }
    it->second.manifest_json = manifest_json;
    it->second.entry = entry;
    return true;
}

bool ComponentRegistry::install(std::string_view manifest_json, EntryFn entry) {
    std::string error;
    auto parsed = parse_manifest(manifest_json, &error);
    if (!parsed) {
        BAMBOO_ERROR("component manifest rejected: %s", error.c_str());
        return false;
    }
    const std::string id = parsed->id;
    if (!install(id, manifest_json, entry)) return false;
    Component& comp = m_components[id];
    comp.parsed = std::move(*parsed);
    comp.parse_tried = true;
    return true;
}

const Manifest* ComponentRegistry::ensure_parsed(const Component& comp) const {
    if (comp.parsed) return &*comp.parsed;
    if (comp.parse_tried) return nullptr;
    comp.parse_tried = true;
    std::string error;
    auto parsed = parse_manifest(comp.manifest_json, &error);
    if (!parsed) {
        BAMBOO_ERROR("component manifest rejected: %s", error.c_str());
        return nullptr;
    }
    comp.parsed = std::move(*parsed);
    return &*comp.parsed;
}

bool ComponentRegistry::update_manifest(Manifest manifest, std::string* error) {
    const auto it = m_components.find(manifest.id);
    if (it == m_components.end()) {
        if (error) *error = "'" + manifest.id + "' is not a registered component";
        return false;
    }
    // The builder is already installed; only the data it reads changes.
    const std::string id = manifest.id;
    it->second.parsed = std::move(manifest);
    it->second.manifest_json = {};
    it->second.parse_tried = true;
    BAMBOO_INFO("component '%s': manifest updated", id.c_str());
    return true;
}

void ComponentRegistry::register_builder(std::string_view id, Builder builder) {
    const auto it = m_components.find(id);
    if (it == m_components.end()) {
        BAMBOO_ERROR("component '%s' registered a builder without a manifest",
                     std::string(id).c_str());
        return;
    }
    it->second.builder = std::move(builder);
    it->second.loaded = true;
}

bool ComponentRegistry::has(std::string_view id) const { return m_components.find(id) != m_components.end(); }

const Manifest* ComponentRegistry::manifest(std::string_view id) const {
    const auto it = m_components.find(id);
    return it == m_components.end() ? nullptr : ensure_parsed(it->second);
}

std::string_view ComponentRegistry::animation(std::string_view id,
                                              std::string_view role) const {
    const Manifest* component = manifest(id);
    if (!component) return {};
    const auto it = component->animations.find(std::string(role));
    return it == component->animations.end() ? std::string_view{} : std::string_view(it->second);
}

Props ComponentRegistry::defaults(std::string_view id) const {
    Props props;
    const Manifest* component = manifest(id);
    if (!component) return props;
    for (const PropSpec& spec : component->props) props.set(spec.key, spec.default_value);
    return props;
}

void ComponentRegistry::preload_parsed() const {
    for (const auto& entry : m_components) ensure_parsed(entry.second);
}

Element ComponentRegistry::create(std::string_view id, Ui& ui, const Props& props) const {
    const auto it = m_components.find(id);
    if (it == m_components.end()) {
        BAMBOO_ERROR("component '%s' is not registered", std::string(id).c_str());
        return Element{};
    }
    const Manifest* man = ensure_parsed(it->second);
    if (!man) {
        BAMBOO_ERROR("component '%s' has no usable manifest", std::string(id).c_str());
        return Element{};
    }
    if (!it->second.loaded) {
        it->second.loaded = true; // set first: a builder must not re-enter
        if (it->second.entry) it->second.entry(const_cast<ComponentRegistry&>(*this));
    }
    if (!it->second.builder) {
        BAMBOO_ERROR("component '%s' registered no builder", std::string(id).c_str());
        return Element{};
    }

    Props merged;
    for (const PropSpec& spec : man->props) {
        merged.set(spec.key, spec.default_value);
        if (spec.required && !props.has(spec.key)) {
            BAMBOO_WARN("component '%s': required prop '%s' is missing", man->id.c_str(),
                        spec.key.c_str());
        }
    }
    merged.merge(props);

    Element root = it->second.builder(ui, merged);
    if (!root.valid()) {
        BAMBOO_ERROR("component '%s': builder returned no element",
                     man->id.c_str());
    }
    // The root knows which component built it: the devtools shows it and the
    // core uses it to resolve per-component paint transitions (hover).
    if (root.valid()) {
        detail::frame().node(root.id()).component = man->id;
        // Manifest animations are opt-in: creating a component never starts
        // hover/enter/loop clips on its own. Call the animation API (or the
        // component's own state hook) when the motion is actually wanted.
        const std::string name = merged.string("name", "");
        if (!name.empty()) {
            bool editable = false;
            bind_named_edit(detail::frame(), root.id(), name, ui, editable);
        }
    }
    return root;
}

size_t ComponentRegistry::size() const { return m_components.size(); }

std::vector<std::string> ComponentRegistry::ids() const {
    std::vector<std::string> out;
    out.reserve(m_components.size());
    for (const auto& [id, comp] : m_components) {
        (void)comp;
        out.push_back(id);
    }
    return out;
}

} // namespace bamboo
