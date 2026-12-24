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

// Realised builder; the C entry in api/ColorPickerApi.hpp calls this.
Element colorpicker_build_impl(Ui& ui, const bamboo::colorpicker::ColorPickerProps& props);

// Convenience inline that the syntax layer can call
inline Element colorpicker_build(Ui& ui, const bamboo::colorpicker::ColorPickerProps& props) {
    return colorpicker_build_impl(ui, props);
}