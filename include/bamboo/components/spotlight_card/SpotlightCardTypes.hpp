#pragma once
#include <string>

namespace bamboo::spotlightcard {

struct SpotlightCardProps {
    float width = 280.0f;
    float height = 170.0f;
    float radius = -1.0f; // < 0 theme.radius_md
    float padding = 16.0f;
    float intensity = 0.18f;
    float spotlight_size = 180.0f;
    std::string title = "Spotlight Card";
    std::string subtitle = "Hover to move the light";
    std::string title_color = ""; // empty -> theme.fg
    std::string subtitle_color = ""; // empty -> theme.fg_muted
    std::string surface = ""; // empty -> theme.surface
    std::string spotlight_color = ""; // empty -> theme.primary
    std::string border_color = ""; // empty -> theme.border
    float title_size = 15.0f;
    float subtitle_size = 11.0f;
};

} // namespace bamboo::spotlightcard
