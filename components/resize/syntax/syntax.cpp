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

#include <bamboo/components/resize/ResizeSyntax.hpp>

#include <bamboo/components/shapes/ShapesApi.hpp>

#include <cmath>
#include <bamboo/components/shapes/ShapesTypes.hpp>
#include <bamboo/ui/theme.hpp>

namespace bamboo::resize::syntax {

void apply(Element& el, const ResizeProps& props) {
    const Theme& theme = Theme::current();
    const bool horizontal = props.axis == ResizeAxis::Horizontal;

    el.bg(colors::transparent).shrink(0.0f).opacity(props.disabled ? 0.45f : 1.0f);

    // A hairline paints its own background so there is never a transparent
    // band (parent background) showing on either side of the line.
    if (props.handle == ResizeHandle::Hairline) {
        el.bg(theme.border);
    }
    if (horizontal) {
        el.w(px(props.thickness)).h(pct(100.0f));
    } else {
        el.h(px(props.thickness)).full_width();
    }

    if (!props.disabled) {
        el.splitter(horizontal ? FlexDirection::Row : FlexDirection::Column)
            .split_ratio(props.ratio)
            .split_limits(props.min_a, props.min_b)
            .split_radius(props.radius < 0.0f ? theme.radius_panel : props.radius)
            .split_key(props.key);
        if (props.handle == ResizeHandle::Hairline) {
            el.split_style_panels(false);
        }
    }

    if (props.handle == ResizeHandle::Hairline) {
        // El borde ES la línea: sin hijos, sin bandas transparentes.
        // Para ángulos no alineados a eje, usar shapes para la línea rotada.
        const float a = std::fmod(props.angle, 360.0f);
        const float na = a < 0.0f ? a + 360.0f : a;
        const bool axis_aligned =
            na < 0.5f || std::abs(na - 90.0f) < 0.5f ||
            std::abs(na - 180.0f) < 0.5f || std::abs(na - 270.0f) < 0.5f ||
            std::abs(na - 360.0f) < 0.5f;

        if (axis_aligned) {
            // Línea sólida de 1 color. El elemento mismo es el borde.
            // Sin hijos, sin anti-aliasing de shapes.
        } else {
            el.bg(colors::transparent);
            shapes::ShapesProps sp;
            sp.shape = shapes::Shape::Line;
            sp.angle = props.angle;
            sp.thickness = props.line_thickness;
            sp.fill = "none";
            sp.stroke = props.line_color.empty() ? std::string("border")
                                                : props.line_color;
            Element line = shapes::build(sp);
            const float box = props.line_thickness > props.thickness
                                  ? props.line_thickness
                                  : props.thickness;
            if (horizontal) {
                line.absolute()
                    .left((props.thickness - box) * 0.5f)
                    .top(0.0f)
                    .w(px(box))
                    .h(pct(100.0f));
            } else {
                line.absolute()
                    .left(0.0f)
                    .top((props.thickness - box) * 0.5f)
                    .w(pct(100.0f))
                    .h(px(box));
            }
            el.child(line);
        }

        // Tirar del flujo para que los paneles se toquen.
        auto& st = el.style();
        const float pull = -props.thickness * 0.5f;
        if (horizontal) {
            st.margin.left = pull;
            st.margin.right = pull;
        } else {
            st.margin.top = pull;
            st.margin.bottom = pull;
        }
        return;
    }

    if (props.handle == ResizeHandle::Line) {
        Element line = div().absolute().bg(theme.border);
        if (horizontal) {
            line.left((props.thickness - 1.0f) * 0.5f)
                .top(0.0f)
                .w(px(1.0f))
                .h(pct(100.0f))
                .rounded(0.5f);
        } else {
            line.left(0.0f)
                .top((props.thickness - 1.0f) * 0.5f)
                .w(pct(100.0f))
                .h(px(1.0f))
                .rounded(0.5f);
        }
        el.child(line);
        return;
    }

    if (props.handle == ResizeHandle::Capsule) {
        Element center = div().absolute().size_full().items_center().justify_center();
        Element capsule = div().bg(theme.border).rounded(1.0f);
        if (horizontal) {
            capsule.w(px(2.0f)).h(px(26.0f));
        } else {
            capsule.w(px(26.0f)).h(px(2.0f));
        }
        center.child(capsule);
        el.child(center);
        return;
    }

    Element dots =
        div().absolute().size_full().items_center().justify_center().gap(4.0f);
    if (horizontal) {
        dots.flex_col();
    } else {
        dots.flex_row();
    }
    for (int i = 0; i < 3; ++i) {
        dots.child(div().w(px(3.0f)).h(px(3.0f)).rounded(1.5f).bg(theme.fg_muted));
    }
    el.child(dots);
}

} // namespace bamboo::resize::syntax
