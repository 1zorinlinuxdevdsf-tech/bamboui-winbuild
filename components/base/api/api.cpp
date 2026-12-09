#include <bamboo/components/base/BaseApi.hpp>

#include <bamboo/components/base/BaseSyntax.hpp>

#include "../logic/BaseLogic.hpp"

namespace bamboo::base {

Element build(const BaseProps& props) {
    Element el = div();
    syntax::apply(el, logic::resolve(props));
    return el;
}

} // namespace bamboo::base
