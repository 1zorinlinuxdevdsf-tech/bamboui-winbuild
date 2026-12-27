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

#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>

#include "../logic/NativeSurfaceLogic.hpp"
#include "../syntax/NativeSurfaceSyntax.hpp"

#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cstdint>
#include <string>

namespace bamboo::native_surface {

Element& attach(Element& element, std::shared_ptr<native::NativeSurface> surface) {
    if (!element.valid() || !surface) return element;
    Node& node = detail::frame().node(element.id());
    if (node.key.empty()) {
        node.key = "native_surface_" +
                   std::to_string(reinterpret_cast<uintptr_t>(surface.get()));
    }
    element.custom_paint(surface);
    element.focusable(true);
    element.on_pointer_down([surface](float x, float y) {
        surface->pointer_down(x, y, 0, 0);
    });
    element.on_pointer_move([surface](float x, float y) {
        surface->pointer_move(x, y, 1, 0);
    });
    element.on_pointer_up([surface](float x, float y) {
        surface->pointer_up(x, y, 0, 0);
    });
    element.on_hover_move([surface](float x, float y) {
        surface->pointer_move(x, y, 0, 0);
    });
    element.on_wheel([surface](float dx, float dy) {
        return surface->wheel(dx, dy, 0);
    });
    element.on_key([surface](int key, int action, int mods) {
        return surface->key(key, action, mods);
    });
    element.on_char([surface](unsigned int codepoint) {
        return surface->char_input(codepoint);
    });
    element.on_ime_commit([surface](std::string_view text) {
        surface->ime_commit(text);
    });
    element.on_layout([surface](Rect rect) {
        if (rect.w > 0.0f && rect.h > 0.0f) {
            surface->resize(uint32_t(rect.w + 0.5f), uint32_t(rect.h + 0.5f));
        }
    });
    return element;
}

Element build(const NativeSurfaceProps& props,
              std::shared_ptr<native::NativeSurface> surface) {
    const logic::ResolvedMetrics m = logic::resolve_metrics(props);
    Element root = bamboo::div();
    root.w(bamboo::px(m.width)).h(bamboo::px(m.height));
    if (surface) {
        surface->set_paint_hz(std::max(0.0f, props.paint_hz));
        surface->set_paused(props.paused);
    }
    syntax::apply_paint(root, props, surface);
    if (!surface) {
        Theme& theme = Theme::current();
        root.flex().items_center().justify_center().bg(theme.surface).border(1.0f, theme.border);
        root.child(bamboo::text("Native Surface"));
    }
    return root;
}

} // namespace bamboo::native_surface
