#include <bamboo/components/base/BaseSyntax.hpp>

#include <bamboo/components/scroll/ScrollApi.hpp>
#include <bamboo/ui/theme.hpp>

namespace bamboo::base::syntax {

void apply(Element& el, const BaseProps& props) {
    const Theme& theme = Theme::current();
    el.size_full().flex_col().bg(theme.bg).p(props.padding).gap(props.gap);
    scroll::apply(el, props.scroll);
}

} // namespace bamboo::base::syntax
