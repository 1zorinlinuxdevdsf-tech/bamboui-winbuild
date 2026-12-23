#pragma once
#include <bamboo/components/scene3d/Scene3DApi.hpp>

namespace bamboo::scene3d::logic {
struct Metrics { float width; float height; float radius; float opacity; };
Metrics resolve_metrics(const Scene3DProps& props);
}
