#include <bamboo/component/entry.hpp>
#include <bamboo/components/base/BaseApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace {

bamboo::Element build_base(bamboo::Ui&, const bamboo::Props& props) {
    bamboo::base::BaseProps values;
    values.padding = static_cast<float>(props.number("padding", values.padding));
    values.gap = static_cast<float>(props.number("gap", values.gap));
    values.scroll = bamboo::scroll::from_props(props, values.scroll);
    return bamboo::base::build(values);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(base, build_base)
