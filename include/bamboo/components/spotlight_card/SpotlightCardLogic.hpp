#pragma once
#include <bamboo/components/spotlight_card/SpotlightCardTypes.hpp>
#include <bamboo/ui/paint.hpp>
namespace bamboo::spotlightcard::logic {
Gradient light_gradient(float px, float py, float width, float height, float size,
                        float intensity, Color color, float presence);
}
