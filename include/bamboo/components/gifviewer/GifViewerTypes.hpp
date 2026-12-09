#pragma once

#include <string>

namespace bamboo::gifviewer {

enum class Fit {
    Stretch, // fill the exact box, allowing distortion
    Contain, // preserve aspect ratio and letterbox
    Cover,   // preserve aspect ratio and crop to fill
};

struct GifViewerProps {
    std::string src{};

    // 0 means derive this axis from the GIF's natural aspect ratio.
    // If both are 0, the GIF's natural pixel size is used.
    float width = 0.0f;
    float height = 0.0f;

    Fit fit = Fit::Cover;

    float radius = 0.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};
    float opacity = 1.0f;
};

} // namespace bamboo::gifviewer
