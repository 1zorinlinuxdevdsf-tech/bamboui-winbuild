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

bool ComponentRegistry::install(std::string_view manifest_json, EntryFn entry) {
    std::string error;
    auto parsed = parse_manifest(manifest_json, &error);
    if (!parsed) {
        BAMBOO_ERROR("component manifest rejected: %s", error.c_str());
        return false;
    }

    const std::string id = parsed->id;
    auto [it, inserted] = m_components.try_emplace(id);
    if (!inserted) {
        BAMBOO_WARN("component '%s' is already registered; skipping", id.c_str());
        return false;
    }
    it->second.manifest = std::move(*parsed);

    // The component registers its generic builder through its C entry point.
    if (entry) entry(*this);

    if (!it->second.builder) {
        BAMBOO_ERROR("component '%s' registered no builder", id.c_str());
        m_components.erase(it);
        return false;
    }

    return true;
}

bool ComponentRegistry::update_manifest(Manifest manifest, std::string* error) {
    const auto it = m_components.find(manifest.id);
    if (it == m_components.end()) {
        if (error) *error = "'" + manifest.id + "' is not a registered component";
        return false;
    }
    // The builder is already installed; only the data it reads changes.
    const std::string id = manifest.id;
    it->second.manifest = std::move(manifest);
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
}

bool ComponentRegistry::has(std::string_view id) const { return m_components.find(id) != m_components.end(); }

const Manifest* ComponentRegistry::manifest(std::string_view id) const {
    const auto it = m_components.find(id);
    return it == m_components.end() ? nullptr : &it->second.manifest;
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

Element ComponentRegistry::create(std::string_view id, Ui& ui, const Props& props) const {
    const auto it = m_components.find(id);
    if (it == m_components.end() || !it->second.builder) {
        BAMBOO_ERROR("component '%s' is not registered", std::string(id).c_str());
        return Element{};
    }

    Props merged;
    for (const PropSpec& spec : it->second.manifest.props) {
        merged.set(spec.key, spec.default_value);
        if (spec.required && !props.has(spec.key)) {
            BAMBOO_WARN("component '%s': required prop '%s' is missing", it->second.manifest.id.c_str(),
                        spec.key.c_str());
        }
    }
    merged.merge(props);

    Element root = it->second.builder(ui, merged);
    if (!root.valid()) {
        BAMBOO_ERROR("component '%s': builder returned no element",
                     it->second.manifest.id.c_str());
    }
    // The root knows which component built it: the devtools shows it and the
    // core uses it to resolve per-component paint transitions (hover).
    if (root.valid()) {
        detail::frame().node(root.id()).component = it->second.manifest.id;
        const std::string name = merged.string("name", "");
        if (!name.empty()) {
            bool editable = false;
            bind_named_edit(detail::frame(), root.id(), name, ui, editable);
        }
    }
    return root;
}

size_t ComponentRegistry::size() const { return m_components.size(); }

} // namespace bamboo
