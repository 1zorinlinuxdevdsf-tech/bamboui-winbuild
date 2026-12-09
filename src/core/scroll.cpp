#include <bamboo/ui/scroll.hpp>

namespace bamboo::scroll {

namespace {
bool g_reveal_on_container_hover_default = true;
}

bool reveal_on_container_hover_default() {
    return g_reveal_on_container_hover_default;
}

void set_reveal_on_container_hover_default(bool enabled) {
    g_reveal_on_container_hover_default = enabled;
}

} // namespace bamboo::scroll
