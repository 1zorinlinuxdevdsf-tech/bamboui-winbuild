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

#include <bamboo/components/slider/SliderSyntax.hpp>

namespace bamboo::slider::syntax {

void apply(Element& el, const SliderProps& props) {
    el.w(px(props.width))
        .h(px(props.height))
        .shrink(0.0f)
        .opacity(props.disabled ? 0.55f : 1.0f);
}

} // namespace bamboo::slider::syntax
