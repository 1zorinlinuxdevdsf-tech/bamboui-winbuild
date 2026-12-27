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
// Public API of the native_surface component: expose a plugin-owned
// bamboo::native::NativeSurface as a sized, focusable, input-forwarding node
// with Style radius/opacity/paint_hz. The registry form paints chrome only.

#include <bamboo/native/NativeSurface.hpp>
#include <bamboo/ui/element.hpp>

#include <memory>

namespace bamboo::native_surface {

inline constexpr float kNativeSurfaceDefaultWidth = 320.0f;
inline constexpr float kNativeSurfaceDefaultHeight = 180.0f;

struct NativeSurfaceProps {
    float width = kNativeSurfaceDefaultWidth;
    float height = kNativeSurfaceDefaultHeight;
    float radius = 0.0f;
    float opacity = 1.0f;
    float paint_hz = 0.0f;
    bool paused = false;
};

// Builds the node. With a null surface the registry form renders a sized
// rounded chrome placeholder; with a surface it attaches custom paint, focus
// and input forwarding.
Element build(const NativeSurfaceProps& props,
              std::shared_ptr<native::NativeSurface> surface = nullptr);

// Attaches an existing surface to any Element and wires focus, layout resize
// and pointer/key/char/wheel/IME callbacks. Keep the element keyed so surface
// focus survives rebuilds.
Element& attach(Element& element, std::shared_ptr<native::NativeSurface> surface);

} // namespace bamboo::native_surface
