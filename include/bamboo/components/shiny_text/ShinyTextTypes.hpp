#pragma once
#include <string>
#include <string_view>

namespace bamboo::shinytext {

// Shared contract with components/shiny_text/data/component.json and the CSS
// clip animations/shiny_text/loop/shine.json.
namespace contract {
inline constexpr std::string_view kComponentId = "shiny_text";
inline constexpr std::string_view kLoopRole = "loop";
inline constexpr std::string_view kShineClipId = "shiny_text/loop/shine";
inline constexpr float kMinFontSize = 6.0f;
inline constexpr float kLeading = 1.15f;
inline constexpr float kShineStopStart = 0.0f;
inline constexpr float kShineStopPeak = 0.22f;
inline constexpr float kShineStopTail = 0.48f;
inline constexpr float kShineStopEnd = 1.0f;
} // namespace contract

struct ShinyTextProps {
    std::string text = "Shiny Text";
    // Empty color strings resolve through Theme::current() tokens.
    std::string color{};
    std::string shine_color{};
    float size = 22.0f;
    bool bold = true;
    float angle = 110.0f;
    bool animated = true;
};

} // namespace bamboo::shinytext
