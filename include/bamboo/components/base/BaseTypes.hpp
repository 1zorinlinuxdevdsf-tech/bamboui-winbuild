#pragma once
#include <bamboo/components/scroll/ScrollTypes.hpp>

namespace bamboo::base {

// Owned by the base component: the root surface of a window.
struct BaseProps {
    float padding = 32.0f;
    float gap = 12.0f;
    // Base is a scrolling viewport by default. Turn it off with scroll.enabled
    // or Props{}.set("scroll", false).
    scroll::ScrollProps scroll{};
};

} // namespace bamboo::base
