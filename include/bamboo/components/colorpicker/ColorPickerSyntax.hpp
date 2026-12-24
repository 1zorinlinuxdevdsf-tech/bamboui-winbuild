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
#include <bamboo/components/input/InputApi.hpp>
#include <bamboo/components/button/ButtonApi.hpp>

namespace bamboo {

// ── Fluent setup helpers ────────────────────────────────────────────────────

/// Initialise a default colour-picker with a hex value.
inline Props colorpicker_start(std::string_view hex = "#808080") {
    Props p;
    p.set("value", std::string(hex));
    return p;
}

/// Show the alpha channel slider.
inline Props colorpicker_alpha(Props p, bool on = true) {
    p.set("show_alpha", on ? "true" : "false");
    return p;
}

/// Toggle preset swatches visibility.
inline Props colorpicker_presets(Props p, bool show = true) {
    p.set("show_presets", show ? "true" : "false");
    return p;
}

// ── Post‑build reader ──────────────────────────────────────────────────────

/// Read the currently selected hex colour from the app state after building.
inline std::string colorpicker_selected(const Ui& ui, const Props& props) {
    return props.string("value", "#000000");
}

} // namespace bamboo