#pragma once
#include <bamboo/components/spotlight_card/SpotlightCardTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>

#include <memory>

namespace bamboo::spotlightcard {

// Reactive pointer state (Signals drive retained bind_style updates without
// rebuilding the tree).
struct SpotlightCardState {
    Signal<float> px{140.0f};
    Signal<float> py{80.0f};
    Signal<float> presence{0.0f};

    void move(float x, float y, float width, float height);
    void enter() { presence.set(1.0f); }
    void leave() { presence.set(0.0f); }
};

struct SpotlightCardBuild {
    Element element;
    std::shared_ptr<SpotlightCardState> state;
};

// Port of React Bits SpotlightCard (https://reactbits.dev/components/spotlight-card).
// MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.
SpotlightCardBuild build_with_state(const SpotlightCardProps& props);
Element build(const SpotlightCardProps& props);

} // namespace bamboo::spotlightcard
