#pragma once
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/text_run.hpp>
#include <string>
#include <vector>

namespace bamboo::txt {

// Style knobs owned by the text component. Resolved per node during layout.
struct TextProps {
    std::string value{};
    float size = 15.0f;
    FontWeight weight = FontWeight::Regular;
    std::string font_family; // empty = default font
    float line_height = 1.35f;
    float letter_spacing = 0.0f;
    TextAlign align = TextAlign::Start;
    TextWrap wrap = TextWrap::Wrap;
    int line_clamp = 0;
    // Parsed inline markdown. Empty means "render value as one plain run".
    bool markdown = true;
    // Text selection and the I-beam. Labels that are chrome (tabs, buttons)
    // turn it off so a click never starts a text selection there.
    bool selectable = true;
    std::vector<TextRun> runs{};
};

struct Metrics {
    float width = 0.0f;
    float height = 0.0f;
    int lines = 0;
};

} // namespace bamboo::txt
