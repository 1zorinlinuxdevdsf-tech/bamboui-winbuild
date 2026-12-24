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

#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

#include <bamboo/components/dynamicimage/DynamicImageLogic.hpp>
#include <bamboo/components/dynamicimage/DynamicImageSyntax.hpp>

#include <algorithm>

namespace bamboo::dynamicimage {

Element build(const DynamicImageProps& props) {
    const DynamicImageProps values = logic::resolve(props);
    const FrameSnapshot frame = values.texture ? values.texture->snapshot() : FrameSnapshot{};

    float width = values.width;
    float height = values.height;
    const float fallback_w = frame.width > 0 ? float(frame.width) : 320.0f;
    const float fallback_h = frame.height > 0 ? float(frame.height) : 180.0f;
    const float aspect = fallback_h > 0.0f ? fallback_w / fallback_h : 16.0f / 9.0f;

    if (width <= 0.0f && height <= 0.0f) {
        width = fallback_w;
        height = fallback_h;
    } else if (width <= 0.0f) {
        width = height * aspect;
    } else if (height <= 0.0f) {
        height = width / aspect;
    }

    Element root = div();
    syntax::apply(root, values, width, height);
    if (frame.valid()) {
        root.image_rgba(frame.rgba, frame.width, frame.height, frame.generation)
            .image_key(values.texture->key())
            .image_fit(syntax::image_fit(values.fit));
    }
    return root;
}

Props to_props(const DynamicImageProps& props) {
    Props out;
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    const char* fit = "contain";
    if (props.fit == Fit::Stretch) fit = "stretch";
    else if (props.fit == Fit::Cover) fit = "cover";
    out.set("fit", fit);
    out.set("radius", double(props.radius));
    out.set("radius_tl", double(props.radius_tl));
    out.set("radius_tr", double(props.radius_tr));
    out.set("radius_br", double(props.radius_br));
    out.set("radius_bl", double(props.radius_bl));
    out.set("border", props.border);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("background", props.background);
    out.set("opacity", double(props.opacity));
    return out;
}

} // namespace bamboo::dynamicimage
