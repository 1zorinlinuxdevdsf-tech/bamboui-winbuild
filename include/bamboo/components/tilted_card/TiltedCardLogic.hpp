#pragma once
#include <bamboo/components/tilted_card/TiltedCardTypes.hpp>
#include <bamboo/ui/signal.hpp>
#include <bamboo/ui/style.hpp>
namespace bamboo::tiltedcard::logic {
void apply_tilt_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
void apply_glare_style(Style& style, const TiltedCardProps& props, const TiltedCardState& state);
}
