#include "TextLogic.hpp"

#include <algorithm>

namespace bamboo::txt::logic {

ResolvedTextStyle resolve(const Style& style, float inherited_size) {
    ResolvedTextStyle resolved;
    resolved.size = style.font_size > 0.0f ? style.font_size : inherited_size;
    if (resolved.size <= 0.0f) resolved.size = 15.0f;
    resolved.line_height = effective_line_height(resolved.size, style.line_height);
    return resolved;
}

float effective_line_height(float size, float multiplier) {
    const float factor = multiplier > 0.0f ? multiplier : 1.35f;
    return std::max(size, size * factor);
}

int effective_line_clamp(const Style& style) {
    return std::max(0, style.line_clamp);
}

} // namespace bamboo::txt::logic
