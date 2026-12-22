#pragma once
#include <bamboo/components/canvas/CanvasApi.hpp>
namespace bamboo::canvas::logic {
struct Metrics { float width; float height; float radius; float opacity; };
Metrics resolve_metrics(const CanvasProps& props, const CanvasPreset* preset);
}
