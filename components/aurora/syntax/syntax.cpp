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

#include <bamboo/components/aurora/AuroraSyntax.hpp>
#include <bamboo/components/aurora/AuroraLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
namespace bamboo::aurora::syntax {
void apply(Element& element, const AuroraProps& props) {
    shadersurface::attach(element, shadersurface::make_state(logic::to_surface_props(props)));
}
}
