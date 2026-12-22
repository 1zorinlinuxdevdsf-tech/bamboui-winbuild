#pragma once
#include <bamboo/ui/signal.hpp>
#include <string>

namespace bamboo::tiltedcard {

struct TiltedCardProps {
    float width = 280.0f;
    float height = 170.0f;
    float radius = -1.0f;
    float padding = 16.0f;
    float max_tilt = 12.0f;
    float perspective = 800.0f;
    float scale_hover = 1.04f;
    float glare = 0.45f;
    std::string title = "Tilted Card";
    std::string subtitle = "Move the pointer to tilt";
    std::string surface = "";
    std::string title_color = "";
    std::string subtitle_color = "";
    std::string border_color = "";
    std::string glare_color = ""; // empty -> Theme::current().fg
    float title_size = 15.0f;
    float subtitle_size = 11.0f;
};

struct TiltedCardState {
    Signal<float> rotate_x{0.0f};
    Signal<float> rotate_y{0.0f};
    Signal<float> scale{1.0f};
    Signal<float> lift{0.0f};
    Signal<float> glare{0.0f};
    Signal<float> glare_x{50.0f};
    Signal<float> glare_y{50.0f};
    float max_tilt = 12.0f;
    float hover_scale = 1.04f;

    void move(float x, float y, float width, float height);
    void leave();
};

} // namespace bamboo::tiltedcard
