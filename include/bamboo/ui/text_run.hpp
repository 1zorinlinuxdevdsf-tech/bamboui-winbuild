#pragma once
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/style.hpp>
#include <string>

namespace bamboo {

// One styled slice of a text node. The core carries runs, but it does not
// parse anything: components decide how a string becomes runs.
struct TextRun {
    std::string text{};
    FontWeight weight = FontWeight::Regular;
    // Precise numeric weight (CSS 1..1000); 0 = use weight.
    float weight_num = 0.0f;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool code = false;
    bool link = false;
    bool image = false;
    // A rounded background behind the run (Discord's mention and channel
    // chips). Additive: runs without it paint exactly as before.
    bool chip = false;
    Color chip_color = colors::transparent;
    // Solid rectangular fill behind the whole run. Unlike chip it has square
    // corners by default (background_radius = 0) and covers the full line
    // height; terminals paint one background per contiguous style run.
    Color background = colors::transparent;
    float background_radius = 0.0f;
    Color color = colors::transparent;
    std::string href{};
    // Font family for this run alone ("monospace" for inline code). Empty
    // uses the node's family.
    std::string font_family{};
};

} // namespace bamboo
