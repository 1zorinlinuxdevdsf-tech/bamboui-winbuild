#pragma once
#include <bamboo/components/tilted_card/TiltedCardTypes.hpp>
#include <bamboo/ui/style.hpp>
namespace bamboo::tiltedcard::logic {
// JS `step(state, key, target, omega, zeta, dt)`: 240 Hz substeps, snap when
// |target-value| < 0.001 and |velocity| < 0.01. Returns true if still moving.
bool spring_step(float& value, float& velocity, float target, float omega, float zeta, float dt);
float smoother(float t);
void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_shadow_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_caption_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
}
