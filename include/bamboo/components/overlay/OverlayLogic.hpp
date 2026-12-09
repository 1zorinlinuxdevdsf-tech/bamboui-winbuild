#pragma once
#include <bamboo/components/overlay/OverlayTypes.hpp>

namespace bamboo::overlay::logic {

// Clamps the values that would otherwise produce a broken box and leaves the
// paint strings for syntax/.
OverlayProps resolve(OverlayProps props);

} // namespace bamboo::overlay::logic
