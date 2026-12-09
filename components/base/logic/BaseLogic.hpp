#pragma once
#include <bamboo/components/base/BaseTypes.hpp>

namespace bamboo::base::logic {

// Pure, headless normalization of the data that comes from the manifest.
BaseProps resolve(BaseProps props);

} // namespace bamboo::base::logic
