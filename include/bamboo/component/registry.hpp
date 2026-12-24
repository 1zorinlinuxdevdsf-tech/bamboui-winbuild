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
#include <bamboo/component/manifest.hpp>
#include <bamboo/ui/element.hpp>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo {

class Ui;

// The core's whole component layer. It stores manifests and one generic
// builder per component, applies the manifest's defaults and distributes the
// call. It never includes a component header or names a component id.
class ComponentRegistry {
public:
    using Builder = std::function<Element(Ui&, const Props&)>;
    using EntryFn = void (*)(ComponentRegistry&);

    // Stores a manifest (unparsed, as a view into the generated table)
    // with its C entry under the given id. FULLY lazy: neither the JSON
    // parse nor the entry call happens here. The manifest is parsed on
    // its first use (manifest/defaults/animation/create) and the entry
    // runs on the first create() of that id, so a component the app never
    // touches costs one map node and nothing else.
    bool install(std::string_view id, std::string_view manifest_json, EntryFn entry);

    // Compatibility overload: derives the id by parsing now (the generated
    // table uses the id form above and never pays the parse up front).
    bool install(std::string_view manifest_json, EntryFn entry);

    // Replaces the manifest of an already registered component, keeping its
    // builder. Used to reload `data/component.json` while the window is open:
    // props defaults and animation bindings are data, the builder is not.
    // Unknown ids are rejected (a manifest cannot invent a component).
    bool update_manifest(Manifest manifest, std::string* error = nullptr);

    // Called by the component entry point (see component/entry.hpp).
    void register_builder(std::string_view id, Builder builder);

    [[nodiscard]] bool has(std::string_view id) const;
    [[nodiscard]] Element create(std::string_view id, Ui& ui, const Props& props = {}) const;
    [[nodiscard]] const Manifest* manifest(std::string_view id) const;

    // The clip id a component binds to a role, or empty when it binds none.
    // This is how data/component.json decides what a component plays.
    [[nodiscard]] std::string_view animation(std::string_view id,
                                        std::string_view role) const;

    // Manifest defaults as a Props bag (used by create and for introspection).
    [[nodiscard]] Props defaults(std::string_view id) const;

    // Parses every known manifest now (entries/builders stay lazy). Hosts
    // call this once the app is loaded (idle, after the first frame) so the
    // parse cost lands off the startup path and later first-uses of a
    // component do not pay it mid-frame. App::run schedules it itself.
    void preload_parsed() const;
    [[nodiscard]] size_t size() const;
    // Registered component ids, sorted. Data-driven galleries and catalog
    // tests use it to walk every manifest without naming components.
    [[nodiscard]] std::vector<std::string> ids() const;

private:
    struct Component {
        std::string_view manifest_json{}; // into the generated table (static)
        EntryFn entry = nullptr;
        // Mutable: create()/manifest() are const, but lazy loading is
        // cache-like state (same pattern as Anim's lazy library load).
        mutable std::optional<Manifest> parsed;
        mutable bool parse_tried = false;
        mutable Builder builder;
        mutable bool loaded = false;
    };

    [[nodiscard]] const Manifest* ensure_parsed(const Component& comp) const;

    std::map<std::string, Component, std::less<>> m_components;
};

// Implemented by the generated table of discovered component folders.
void load_components(ComponentRegistry& registry);

} // namespace bamboo
