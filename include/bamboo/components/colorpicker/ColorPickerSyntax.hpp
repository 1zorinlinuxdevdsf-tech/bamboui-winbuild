// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <bamboo/bamboo.hpp>
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>
#include <bamboo/components/colorpicker/ColorPickerLogic.hpp>

namespace bamboo {

// ── Fluent setup helpers ────────────────────────────────────────────────────

/// Initialise a neutral colour-picker with a hex value.
inline Props colorpicker_start(std::string_view hex = "#808080") {
    Props p;
    p.set("value", std::string(hex));
    return p;
}

/// Show or hide the alpha channel slider (real boolean prop).
inline Props colorpicker_alpha(Props p, bool on = true) {
    p.set("show_alpha", on);
    return p;
}

/// Toggle preset swatches visibility (real boolean prop).
inline Props colorpicker_presets(Props p, bool show = true) {
    p.set("show_presets", show);
    return p;
}

/// Toggle the saturation/value gradient canvas.
inline Props colorpicker_gradient(Props p, bool show = true) {
    p.set("show_gradient", show);
    return p;
}

/// Toggle the hue ramp slider.
inline Props colorpicker_hue_slider(Props p, bool show = true) {
    p.set("show_hue_slider", show);
    return p;
}

/// Toggle the editable hex row.
inline Props colorpicker_hex(Props p, bool show = true) {
    p.set("show_hex", show);
    return p;
}

/// Toggle the copy-to-clipboard button.
inline Props colorpicker_copy(Props p, bool show = true) {
    p.set("show_copy", show);
    return p;
}

/// Toggle the optional preview strip.
inline Props colorpicker_preview(Props p, bool show = false) {
    p.set("show_preview", show);
    return p;
}

/// Toggle compact layout (explicit style fields still override its scaling).
inline Props colorpicker_compact(Props p, bool compact = true) {
    p.set("compact", compact);
    return p;
}

/// Override the preset swatch list with comma-separated hex colours.
inline Props colorpicker_preset_list(Props p, std::string_view csv) {
    p.set("presets", std::string(csv));
    return p;
}

// ── Post‑build reader ──────────────────────────────────────────────────────

/// Reads the currently selected hex colour from Ui::state() for the picker's
/// state_key, falling back to the value prop (normalised) or "#808080".
inline std::string colorpicker_selected(const Ui& ui, const Props& props) {
    std::string key = props.string("state_key", "colorpicker");
    if (key.empty()) key = "colorpicker";
    std::string hex = colorpicker::logic::normalize_hex(
        const_cast<Ui&>(ui).state().get_string(key, ""));
    if (hex.empty()) hex = colorpicker::logic::normalize_hex(props.string("value", ""));
    if (hex.empty()) hex = "#808080";
    return hex;
}

} // namespace bamboo
