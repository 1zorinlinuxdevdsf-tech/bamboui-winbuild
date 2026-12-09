#include <bamboo/components/slider/SliderSyntax.hpp>

namespace bamboo::slider::syntax {

void apply(Element& el, const SliderProps& props) {
    el.w(px(props.width))
        .h(px(props.height))
        .shrink(0.0f)
        .opacity(props.disabled ? 0.55f : 1.0f);
}

} // namespace bamboo::slider::syntax
