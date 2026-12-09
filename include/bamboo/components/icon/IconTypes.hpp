#pragma once
#include <string>
#include <string_view>

namespace bamboo::icon {

// A compile-time icon handle. Generated package headers create these, e.g.
// `inline constexpr Icon house{"proicons:house", "node_modules/.../house.js"};`.
// `path` is optional and lets generated handles read just their own asset
// instead of scanning every installed icon package at startup.
struct Icon {
    std::string_view name{};
    std::string_view path{};
};

// A monochrome SVG icon. `name` resolves through icons::IconPack; a raw SVG
// string is also accepted, so packages can pass their own asset inline.
struct IconProps {
    std::string name{"home"};
    float size = 20.0f;
    std::string color{}; // empty = theme.fg
    std::string path{};  // optional direct SVG/JS asset; skips package lookup
};

} // namespace bamboo::icon
