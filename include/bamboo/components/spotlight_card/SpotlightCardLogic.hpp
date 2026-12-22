#pragma once
#include <bamboo/components/spotlight_card/SpotlightCardTypes.hpp>
#include <bamboo/ui/paint.hpp>
namespace bamboo::spotlightcard::logic {
// Exact React Bits falloff(): core = (1-softness)^1.5 * 0.85, then
// smooth + (glow - smooth) * softness where g=(t-core)/(1-core).
float falloff_alpha(float t, float softness);
// Builds the radial light gradient (circle or beam) with 4 sampled stops from
// the original 16-stop falloff curve (renderer gradient limit).
Gradient light_gradient(float px, float py, float width, float height, float size,
                        float softness, float intensity, Color color, float presence,
                        bool beam, float flare);
Gradient edge_gradient(float px, float py, float width, float height, float size,
                       Color color, float presence, float border_glow, float flare, bool beam);
}
