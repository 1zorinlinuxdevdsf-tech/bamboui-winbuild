#include <bamboo/components/resize/ResizeLogic.hpp>

#include <algorithm>

namespace bamboo::resize::logic {

ResizeProps resolve(ResizeProps props) {
    props.thickness = std::clamp(props.thickness, 1.0f, 64.0f);
    props.ratio = std::clamp(props.ratio, 0.0f, 1.0f);
    props.min_a = std::max(0.0f, props.min_a);
    props.min_b = std::max(0.0f, props.min_b);
    if (props.radius >= 0.0f) props.radius = std::max(0.0f, props.radius);

    if (props.line_thickness <= 0.0f) {
        props.line_thickness = props.thickness;
    } else {
        props.line_thickness = std::clamp(props.line_thickness, 1.0f, 64.0f);
    }

    // A hairline has no lane beyond the line itself: the grab area is exactly
    // the painted line, so there is no transparent band showing the parent
    // background on either side.
    if (props.handle == ResizeHandle::Hairline) {
        props.thickness = props.line_thickness;
    }

    // A negative angle means "follow the separator" so the common case needs
    // no explicit value and still reads as a line along the split.
    if (props.angle < 0.0f) {
        props.angle = (props.axis == ResizeAxis::Horizontal) ? 90.0f : 0.0f;
    }
    return props;
}

} // namespace bamboo::resize::logic
