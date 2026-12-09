#pragma once
#include <bamboo/component/manifest.hpp>
#include <bamboo/ui/element.hpp>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace bamboo {

class Ui;

// The core's whole component layer. It stores manifests and one generic
// builder per component, applies the manifest's defaults and distributes the
// call. It never includes a component header or names a component id.
class ComponentRegistry {
public:
    using Builder = std::function<Element(Ui&, const Props&)>;
    using EntryFn = void (*)(ComponentRegistry&);

    // Reads a manifest and asks the component's C entry to register its builder.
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
    [[nodiscard]] size_t size() const;

private:
    struct Component {
        Manifest manifest;
        Builder builder;
    };

    std::map<std::string, Component, std::less<>> m_components;
};

// Implemented by the generated table of discovered component folders.
void load_components(ComponentRegistry& registry);

} // namespace bamboo
