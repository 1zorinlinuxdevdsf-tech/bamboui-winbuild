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

#include "CanvasSyntax.hpp"
#include "../logic/CanvasLogic.hpp"
namespace bamboo::canvas::syntax {
void apply(Element& element, const CanvasProps& props, const CanvasPreset* preset,
           const std::shared_ptr<Canvas2D>& canvas) {
    const logic::Metrics m = logic::resolve_metrics(props, preset);
    element.w(bamboo::px(m.width)).h(bamboo::px(m.height)).rounded(m.radius).opacity(m.opacity);
    if (canvas) attach(element, canvas);
}
}
