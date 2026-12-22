#pragma once
#include <string>

namespace bamboo::shinytext {

struct ShinyTextProps {
    std::string text = "Shiny Text";
    std::string color = "#b5b5b5";
    std::string shine_color = "#ffffff";
    float size = 22.0f;
    bool bold = true;
    float angle = 110.0f;
    bool animated = true;
};

} // namespace bamboo::shinytext
