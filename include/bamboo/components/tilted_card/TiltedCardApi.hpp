#pragma once
#include <bamboo/components/tilted_card/TiltedCardTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>
#include <memory>

namespace bamboo {
class Ui;
}
namespace bamboo::tiltedcard {

struct TiltedCardBuild {
    Element element;
    std::shared_ptr<TiltedCardState> state;
};

// Port of React Bits TiltedCard. When `ui` is live the spring physics runs on
// a 60 Hz schedule_after timer; without ui the state is advanced manually via
// state->step(dt, props).
TiltedCardBuild build_with_state(const TiltedCardProps& props, Ui* ui = nullptr);
Element build(const TiltedCardProps& props, Ui* ui = nullptr);

} // namespace bamboo::tiltedcard
