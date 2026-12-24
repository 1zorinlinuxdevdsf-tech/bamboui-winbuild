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

namespace bamboo::gifviewer {

enum class Fit {
    Stretch, // fill the exact box, allowing distortion
    Contain, // preserve aspect ratio and letterbox
    Cover,   // preserve aspect ratio and crop to fill
};

struct GifViewerProps {
    std::string src{};

    // 0 means derive this axis from the GIF's natural aspect ratio.
    // If both are 0, the GIF's natural pixel size is used.
    float width = 0.0f;
    float height = 0.0f;

    Fit fit = Fit::Cover;

    float radius = 0.0f;
    float radius_tl = -1.0f;
    float radius_tr = -1.0f;
    float radius_br = -1.0f;
    float radius_bl = -1.0f;

    bool border = false;
    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};
    float opacity = 1.0f;
};

} // namespace bamboo::gifviewer
