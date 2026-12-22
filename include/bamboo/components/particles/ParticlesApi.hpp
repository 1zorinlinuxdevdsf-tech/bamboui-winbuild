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
