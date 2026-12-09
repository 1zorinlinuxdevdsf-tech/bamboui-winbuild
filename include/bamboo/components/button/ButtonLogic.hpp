#pragma once
#include <bamboo/components/button/ButtonTypes.hpp>

namespace bamboo::button::logic {

// Keeps the component's geometry sane without touching theme or GPU state.
ButtonProps resolve(ButtonProps props);

} // namespace bamboo::button::logic
