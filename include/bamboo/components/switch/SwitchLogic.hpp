#pragma once
#include <bamboo/components/switch/SwitchTypes.hpp>

namespace bamboo::toggle::logic {

// Fills in derived values: track and thumb sides that fit the props, an
// automatic radius (pill track, circular thumb) and a content side proportional
// to the thumb.
SwitchProps resolve(SwitchProps props);

// Thumb offset inside the track, in the track's local coordinates. `t` is the
// eased travel, 0 for off and 1 for on, so an animation only interpolates.
float thumb_x(const SwitchProps& props, float t);
float thumb_x(const SwitchProps& props);
float thumb_y(const SwitchProps& props);

} // namespace bamboo::toggle::logic
