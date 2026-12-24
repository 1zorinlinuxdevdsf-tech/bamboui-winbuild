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