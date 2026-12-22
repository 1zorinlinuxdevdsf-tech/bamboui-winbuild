#pragma once
// Centralised labels for the devtools overlay/diagnostics (the repo has no
// translation layer; new UI/diagnostic strings live here as named constants
// instead of inline literals).

#include <string_view>

namespace bamboo::devtools::labels {

inline constexpr std::string_view kLayoutOverlayButton = "Recuadros";
inline constexpr std::string_view kOverflowLabel = "overflow";
inline constexpr std::string_view kOverflowMarker = "!";
inline constexpr std::string_view kOverflowPrefix = "overflow +";
inline constexpr std::string_view kOverflowSuffix = " px";

} // namespace bamboo::devtools::labels
