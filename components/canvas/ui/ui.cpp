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

#include "CanvasUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>

namespace bamboo::canvas::ui {
Element build(const CanvasProps& props) { return ::bamboo::canvas::build(props); }
}

namespace {
using namespace bamboo;

canvas::CanvasProps to_props(const Props& props) {
    canvas::CanvasProps out;
    out.preset = props.string("preset", out.preset);
    out.width = float(props.number("width", out.width));
    out.height = float(props.number("height", out.height));
    out.radius = float(props.number("radius", out.radius));
    out.opacity = float(props.number("opacity", out.opacity));
    out.paint_hz = float(props.number("paint_hz", out.paint_hz));
    out.paused = props.boolean("paused", out.paused);
    return out;
}

Element build_canvas(Ui&, const Props& props) {
    return canvas::ui::build(to_props(props));
}
} // namespace

BAMBOO_COMPONENT_ENTRY(canvas, build_canvas)
