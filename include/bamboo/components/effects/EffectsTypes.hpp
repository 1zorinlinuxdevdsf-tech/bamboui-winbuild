#pragma once
#include <string>

namespace bamboo::effects {

// Data of one effects node. The component is the declarative face of
// Style::effect: it turns props into the backdrop effect the renderer runs.
struct EffectProps {
    std::string kind = "blur";
    // Gaussian standard deviation, logical px.
    float blur = 8.0f;
    // Vertical mask over the node box, 0..1 of its height.
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;
};

} // namespace bamboo::effects
