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

#include <bamboo/components/text/TextSyntax.hpp>

namespace bamboo::txt::syntax {

void apply(Element& el, const TextProps& props) {
    el.text_size(props.size)
        .font_weight(props.weight)
        .leading(props.line_height)
        .letter_spacing(props.letter_spacing)
        .text_align(props.align)
        .text_wrap(props.wrap)
        .line_clamp(props.line_clamp)
        .text_selectable(props.selectable);
    if (props.weight_num > 0.0f) el.font_weight_num(props.weight_num);
}

} // namespace bamboo::txt::syntax
