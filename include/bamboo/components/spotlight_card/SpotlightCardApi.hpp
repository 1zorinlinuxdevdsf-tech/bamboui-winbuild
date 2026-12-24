// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
