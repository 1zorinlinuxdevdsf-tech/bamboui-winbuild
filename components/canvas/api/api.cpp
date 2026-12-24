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

#include <bamboo/components/canvas/CanvasApi.hpp>

#include <bamboo/core/log.hpp>

#include "../logic/CanvasLogic.hpp"
#include "../syntax/CanvasSyntax.hpp"

namespace bamboo::canvas {

Element& attach(Element& element, std::shared_ptr<Canvas2D> canvas) {
    if (!element.valid() || !canvas) return element;
    element.custom_paint(std::move(canvas));
    return element;
}

Element build(const CanvasProps& props) {
    std::shared_ptr<Canvas2D> canvas = props.canvas;
    const CanvasPreset* preset = nullptr;
    if (!canvas) {
        CanvasPresetLibrary& lib = library();
        if (lib.size() == 0) lib.load();
        preset = lib.find(props.preset);
        canvas = std::make_shared<Canvas2D>();
        if (preset) {
            std::string error;
            if (!apply_preset(*canvas, preset->json, &error)) {
                BAMBOO_ERROR("%s", error.c_str());
            }
            if (props.paint_hz >= 0.0f) canvas->set_paint_hz(props.paint_hz);
            else canvas->set_paint_hz(preset->paint_hz);
        } else {
            BAMBOO_ERROR("canvas: unknown preset '%s'", props.preset.c_str());
            canvas->set_fill(Paint::solid(colors::transparent));
        }
    }
    if (props.paint_hz >= 0.0f) canvas->set_paint_hz(props.paint_hz);
    if (props.paused) canvas->set_paused(true);
    Element root = bamboo::div();
    syntax::apply(root, props, preset, canvas);
    return root;
}

} // namespace bamboo::canvas
