#pragma once
#include <bamboo/ui/style.hpp>

namespace bamboo::txt::logic {

struct ResolvedTextStyle {
    float size = 15.0f;
    float line_height = 1.35f;
};

// Pure style resolution for the text widget (no GPU, no font access).
ResolvedTextStyle resolve(const Style& style, float inherited_size);
float effective_line_height(float size, float multiplier);
int effective_line_clamp(const Style& style);

} // namespace bamboo::txt::logic
