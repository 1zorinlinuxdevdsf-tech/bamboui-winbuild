#include <bamboo/components/titlebar/TitlebarLogic.hpp>
#include <bamboo/components/titlebar/TitlebarTypes.hpp>

namespace bamboo::titlebar::logic {

TitlebarProps resolve(TitlebarProps props) {
    if (props.height < 20.0f) props.height = 20.0f;
    return props;
}

} // namespace bamboo::titlebar::logic