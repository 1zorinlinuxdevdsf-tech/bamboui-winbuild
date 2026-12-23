#pragma once
#include <string>

namespace bamboo::countup {

struct CountUpProps {
    std::string name = "count_up"; // stable identity for the live timer
    double from = 0.0;
    double to = 1000.0;
    double value = -1.0; // >= 0 renders this fixed value instead
    float duration = 1.6f;
    float delay = 0.2f;
    std::string easing = "out_cubic";
    std::string prefix = "";
    std::string suffix = "";
    std::string separator = ",";
    int decimals = 0;
    bool compact = false;
    float size = 28.0f;
    bool bold = true;
    std::string color = "";
    bool auto_play = true;
};

} // namespace bamboo::countup
