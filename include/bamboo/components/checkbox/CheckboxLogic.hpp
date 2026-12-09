#pragma once
#include <bamboo/components/checkbox/CheckboxTypes.hpp>

#include <string_view>

namespace bamboo::checkbox::logic {

// Fills in derived values: a positive size, a tick side proportional to the box
// and a radius that never exceeds half the box.
CheckboxProps resolve(CheckboxProps props);

// The tick used when `check` is empty. A stroked polyline, so it renders with
// any tint and scales with the box.
std::string_view default_check_svg();

} // namespace bamboo::checkbox::logic
