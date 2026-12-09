#pragma once
#include <bamboo/components/colorpicker/ColorPickerTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::colorpicker {

/// Builds the colour-picker UI. The returned Element is a self-contained
/// control: preview square, clickable gradient area for hue/lightness selection,
/// single alpha (opacity) slider, hex input with copy button, and preset swatches.
/// State is host-owned via the given state_key; this component only reads/writes ui.state().
Element build(Ui& ui, const ColorPickerProps& props);

} // namespace bamboo::colorpicker