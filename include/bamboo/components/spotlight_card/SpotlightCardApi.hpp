#pragma once
#include <bamboo/components/spotlight_card/SpotlightCardTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>
#include <memory>

namespace bamboo {
class Ui;
}
namespace bamboo::spotlightcard {

struct SpotlightCardBuild {
    Element element;
    std::shared_ptr<SpotlightCardState> state;
};

// Port of React Bits SpotlightCard. With a live `ui` the 60 Hz timer reads
// Ui::pointer_position() for proximity tracking outside the card and drives
// the smoothing/presence/flare state; without ui state->step(dt, props) is
// deterministic and headless-testable.
SpotlightCardBuild build_with_state(const SpotlightCardProps& props, Ui* ui = nullptr);
Element build(const SpotlightCardProps& props, Ui* ui = nullptr);

} // namespace bamboo::spotlightcard
