#pragma once
#include <bamboo/components/waves/WavesLogic.hpp>
#include <bamboo/components/waves/WavesTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <memory>

namespace bamboo::waves {
struct WavesBuild {
    Element element;
    std::shared_ptr<WavesState> state;
};
WavesBuild build_with_state(const WavesProps& props);
Element build(const WavesProps& props);
} // namespace bamboo::waves
