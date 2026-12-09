#pragma once
#include <bamboo/components/base/BaseTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::base {

// Builds the full-window surface. Other components may host themselves inside
// the returned element instead of starting from a core div().
Element build(const BaseProps& props);

} // namespace bamboo::base
