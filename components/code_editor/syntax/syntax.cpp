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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>

namespace bamboo::code_editor::syntax {

void apply(Element& el, const CodeEditorProps& props) {
    el.text_size(props.size)
        .leading(1.35f)
        .text_wrap(TextWrap::NoWrap)
        .text_selectable(props.selectable);
    if (props.syntax != "none") {
        el.text_runs(bamboo::code_editor::syntax_runs(props.value, props.syntax));
    }
}

} // namespace bamboo::code_editor::syntax
