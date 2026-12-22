#pragma once
#include <bamboo/bamboo.hpp>

namespace gpu_showcase {
struct ShowcaseState;
bamboo::Theme theme();
bamboo::Element build(bamboo::Ui& ui);
} // namespace gpu_showcase
