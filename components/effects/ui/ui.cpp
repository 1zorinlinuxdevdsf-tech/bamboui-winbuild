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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/effects/EffectsLogic.hpp>
#include <bamboo/components/effects/EffectsSyntax.hpp>

namespace {

using namespace bamboo;

Element build_effects(Ui& ui, const Props& props) {
    (void)ui;
    const effects::EffectProps values = effects::logic::resolve(effects::syntax::from_props(props));
    Element root = div();
    effects::syntax::apply(root, values);
    return root;
}

} // namespace

BAMBOO_COMPONENT_ENTRY(effects, build_effects)
