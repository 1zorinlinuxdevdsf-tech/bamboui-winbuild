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

#include "NativeSurfaceUi.hpp"

#include <bamboo/component/entry.hpp>

namespace bamboo::native_surface::ui {

Element build(const NativeSurfaceProps& props) {
    return ::bamboo::native_surface::build(props);
}

} // namespace bamboo::native_surface::ui

namespace {
using namespace bamboo;

native_surface::NativeSurfaceProps to_props(const Props& props) {
    native_surface::NativeSurfaceProps out;
    out.width = float(props.number("width", out.width));
    out.height = float(props.number("height", out.height));
    out.radius = float(props.number("radius", out.radius));
    out.opacity = float(props.number("opacity", out.opacity));
    out.paint_hz = float(props.number("paint_hz", out.paint_hz));
    out.paused = props.boolean("paused", out.paused);
    return out;
}

Element build_native_surface(Ui&, const Props& props) {
    return native_surface::ui::build(to_props(props));
}
} // namespace

BAMBOO_COMPONENT_ENTRY(native_surface, build_native_surface)
