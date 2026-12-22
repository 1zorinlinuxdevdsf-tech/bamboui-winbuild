#pragma once
#include <bamboo/components/tilted_card/TiltedCardTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>

#include <memory>

namespace bamboo::tiltedcard {

struct TiltedCardBuild {
    Element element;
    std::shared_ptr<TiltedCardState> state;
};

// Port of React Bits TiltedCard (https://reactbits.dev/components/tilted-card).
// MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.
TiltedCardBuild build_with_state(const TiltedCardProps& props);
Element build(const TiltedCardProps& props);

} // namespace bamboo::tiltedcard
