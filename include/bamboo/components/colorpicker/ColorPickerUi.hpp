#pragma once
#include <bamboo/bamboo.hpp>
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

// Realised builder; the C entry in api/ColorPickerApi.hpp calls this.
Element colorpicker_build_impl(Ui& ui, const bamboo::colorpicker::ColorPickerProps& props);

// Convenience inline that the syntax layer can call
inline Element colorpicker_build(Ui& ui, const bamboo::colorpicker::ColorPickerProps& props) {
    return colorpicker_build_impl(ui, props);
}