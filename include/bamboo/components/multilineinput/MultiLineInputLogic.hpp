#pragma once
#include <bamboo/components/multilineinput/MultiLineInputTypes.hpp>

namespace bamboo::multilineinput::logic {

// Keeps geometry sane without reading theme or GPU state.
MultilineInputProps resolve(MultilineInputProps props);

} // namespace bamboo::multilineinput::logic
