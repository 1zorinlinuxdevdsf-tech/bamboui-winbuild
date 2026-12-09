#include <bamboo/components/imagecontainer/ImageContainerApi.hpp>

#include <bamboo/components/imagecontainer/ImageContainerLogic.hpp>
#include <bamboo/components/imagecontainer/ImageContainerSyntax.hpp>

#include "render/image_cache.hpp"

#include <algorithm>

namespace bamboo::imagecontainer {

Element build(const ImageContainerProps& props) {
    const ImageContainerProps values = logic::resolve(props);
    const render::ImageInfo info = render::image_info(values.src);

    float width = values.width;
    float height = values.height;
    const float fallback_w = info.width > 0 ? float(info.width) : 200.0f;
    const float fallback_h = info.height > 0 ? float(info.height) : 140.0f;
    const float aspect = fallback_h > 0.0f ? fallback_w / fallback_h : 1.0f;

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
    root.image_path(values.src).image_fit(syntax::image_fit(values.fit));
    return root;
}

Props to_props(const ImageContainerProps& props) {
    Props out;
    out.set("src", props.src);
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    const char* fit = "cover";
    if (props.fit == Fit::Stretch) fit = "stretch";
    else if (props.fit == Fit::Contain) fit = "contain";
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

} // namespace bamboo::imagecontainer
