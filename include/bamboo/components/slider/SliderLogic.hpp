#pragma once
#include <bamboo/components/slider/SliderTypes.hpp>

namespace bamboo::slider::logic {

SliderProps resolve(SliderProps props);
float fraction(const SliderProps& props);
float value_at(const SliderProps& props, float normalized_x);

} // namespace bamboo::slider::logic
