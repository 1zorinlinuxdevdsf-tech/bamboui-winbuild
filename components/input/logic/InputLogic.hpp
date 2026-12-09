#pragma once
#include <bamboo/components/input/InputTypes.hpp>

namespace bamboo::field::logic {

// Keeps the component's geometry sane without touching theme or GPU state.
InputProps resolve(InputProps props);

} // namespace bamboo::field::logic
