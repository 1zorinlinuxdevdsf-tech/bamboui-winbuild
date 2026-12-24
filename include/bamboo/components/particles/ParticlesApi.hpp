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
#include <bamboo/components/particles/ParticlesLogic.hpp>
#include <bamboo/components/particles/ParticlesTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <memory>

namespace bamboo::particles {

struct ParticlesBuild {
    Element element;
    std::shared_ptr<ParticlesState> state;
};

ParticlesBuild build_with_state(const ParticlesProps& props);
Element build(const ParticlesProps& props);

} // namespace bamboo::particles
