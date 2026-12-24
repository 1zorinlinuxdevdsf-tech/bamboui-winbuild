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
