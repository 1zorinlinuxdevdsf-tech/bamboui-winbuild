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

// Native Surface example: load example_native_surface_plugin from disk and
// embed its PRIMITIVES frame inside a BamboUI window.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>

#include <cstdio>
#include <memory>

#ifndef BAMBOO_NATIVE_EXAMPLE_PLUGIN
#error "BAMBOO_NATIVE_EXAMPLE_PLUGIN must be defined by CMake"
#endif

using namespace bamboo;

int main() {
    std::string error;
    auto module = native::NativeModule::load(BAMBOO_NATIVE_EXAMPLE_PLUGIN, &error);
    if (!module) {
        std::fprintf(stderr, "native_surface example: %s\n", error.c_str());
        return 1;
    }
    native::NativeSurfaceOptions options;
    options.mode = native::NativeSurfaceMode::Primitives;
    options.width = 440;
    options.height = 280;
    options.paint_hz = 30.0f;
    auto surface = native::NativeSurface::create(module, options, &error);
    if (!surface) {
        std::fprintf(stderr, "native_surface example: %s\n", error.c_str());
        return 1;
    }

    WindowOptions window;
    window.title = "BamboUI · Native Surface";
    window.width = 720;
    window.height = 480;
    Theme theme = Theme::dark();
    return App::run(window, theme, [surface](Ui& ui) {
        surface->set_repaint_callback([&ui]() { ui.request_repaint(); });
        native_surface::NativeSurfaceProps props;
        props.width = 440;
        props.height = 280;
        props.radius = 18;
        return div()
            .flex()
            .items_center()
            .justify_center()
            .size_full()
            .child(native_surface::build(props, surface));
    });
}
