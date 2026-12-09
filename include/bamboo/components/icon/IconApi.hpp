#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/components/icon/IconTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::icon {

// Chainable, React-like icon handle:
//
//   icon::set(house).size(24).color("#68d391")
//   icon::set(folder)
//
class IconBuilder {
public:
    explicit IconBuilder(std::string_view name);
    explicit IconBuilder(Icon icon);

    IconBuilder& size(float px);
    IconBuilder& color(std::string_view value);
    [[nodiscard]] Element build() const;
    operator Element() const { return build(); }

private:
    IconProps m_props;
};

// Builds an icon node. Names come from icons::load_node_modules() or
// icons::load_directory(); "lucide:house" and "house" both work.
Element build(const IconProps& props);

// `icon::set(house)` where house comes from a generated package header, or
// `icon::set("house")` for runtime names.
IconBuilder set(Icon icon);
IconBuilder set(std::string_view name);

// Generic Props form used by ComponentRegistry.
Props to_props(const IconProps& props);

// Convenience wrappers for the global pack.
std::size_t load_node_modules(std::string_view root = "node_modules");
std::size_t load_directory(std::string_view directory, std::string_view prefix = {});

} // namespace bamboo::icon
