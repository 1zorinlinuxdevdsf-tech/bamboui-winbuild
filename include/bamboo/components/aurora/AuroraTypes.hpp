#pragma once
#include <string>

namespace bamboo::aurora {

struct AuroraProps {
    float width = 360.0f;
    float height = 200.0f;
    float radius = 0.0f;
    float opacity = 1.0f;
    std::string color_a = "#7c5cff";
    std::string color_b = "#2ee6d6";
    std::string color_c = "#ff5fa2";
    std::string background = "#06070d";
    float speed = 0.45f;
    float amplitude = 0.34f;
    float density = 2.3f;
    float intensity = 1.0f;
    float paint_hz = -1.0f;
    bool paused = false;
    bool pointer_follow = false;
};

} // namespace bamboo::aurora
