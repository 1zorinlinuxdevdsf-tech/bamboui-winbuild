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
    Color color = colors::transparent;
    std::string href{};
};

} // namespace bamboo
