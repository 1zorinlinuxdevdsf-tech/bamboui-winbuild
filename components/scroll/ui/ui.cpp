#include <bamboo/component/entry.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace {

bamboo::Element build_scroll(bamboo::Ui&, const bamboo::Props& props) {
    return bamboo::scroll::build(bamboo::scroll::from_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(scroll, build_scroll)
