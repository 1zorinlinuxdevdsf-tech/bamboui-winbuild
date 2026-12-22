#pragma once
#include <string>

namespace bamboo::colorpicker {

/// Encapsulates the data the colour-picker component understands.
struct ColorPickerProps {
    std::string value;       // current hex "#RRGGBB"
    int width = 280;         // control width in logical pixels
    bool show_alpha = false; // show alpha channel slider
    bool show_presets = true; // show preset colour swatches
    bool compact = false;    // tighter padding/field for small previews
    double alpha = 1.0;      // current alpha (0..1)
    std::string state_key;   // host state key to read/write the selected colour
};

} // namespace bamboo::colorpicker