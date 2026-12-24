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

// BamboUI · GPU / Canvas 2D / Scene3D / custom effects / ported components.
// Data-driven showcase: shader surface presets, a live Canvas2D, two Scene3D
// presets, three WGSL post-process chains and the five ported components.

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · GPU / Canvas2D / Scene3D";
    options.width = 1320;
    options.height = 940;
    return options;
}

Theme bamboo_app_theme() { return gpu_showcase::theme(); }

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), gpu_showcase::build);
}
