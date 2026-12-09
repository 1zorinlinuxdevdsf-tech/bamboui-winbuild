#pragma once
#include <bamboo/components/scroll/ScrollTypes.hpp>

namespace bamboo::scroll::logic {

// Clamps the geometric options and keeps the hover bar at least as wide as the
// resting bar.
ScrollProps resolve(ScrollProps props);

} // namespace bamboo::scroll::logic
