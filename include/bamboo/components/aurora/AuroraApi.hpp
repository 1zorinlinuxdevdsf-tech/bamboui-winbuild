#pragma once
#include <bamboo/components/aurora/AuroraTypes.hpp>
#include <bamboo/ui/element.hpp>
namespace bamboo::aurora {
// Port of React Bits Aurora (https://reactbits.dev/backgrounds/aurora) on the
// shader_surface preset "aurora": MV+Commons Clause v1.0, (c) 2026 David Haz.
Element build(const AuroraProps& props);
}
