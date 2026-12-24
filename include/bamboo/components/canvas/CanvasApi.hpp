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
// Public API of the canvas component: wrap a Canvas2D (or a declarative
// canvas/<id>.json preset) in a sized node integrated with Style/layout.

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/canvas/CanvasPreset.hpp>
#include <bamboo/ui/element.hpp>

#include <memory>
#include <string>

namespace bamboo::canvas {

struct CanvasProps {
    std::string preset = std::string(kDefaultCanvasPreset);
    float width = 0.0f;   // <= 0 uses preset width (or kDefaultCanvasWidth)
    float height = 0.0f;  // <= 0 uses preset height (or kDefaultCanvasHeight)
    float radius = -1.0f; // < 0 uses preset radius
    float opacity = 1.0f;
    float paint_hz = -1.0f; // < 0 keeps the canvas/preset cadence
    bool paused = false;
    // Optional app-owned canvas; when set the preset is ignored.
    std::shared_ptr<Canvas2D> canvas{};
};

Element build(const CanvasProps& props);
Element& attach(Element& element, std::shared_ptr<Canvas2D> canvas);

} // namespace bamboo::canvas
