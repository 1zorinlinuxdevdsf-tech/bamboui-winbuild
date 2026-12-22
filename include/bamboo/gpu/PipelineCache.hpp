#pragma once
// In-memory pipeline cache keyed by a content hash of WGSL source + pipeline
// state (entry points, color/depth formats, blend, topology, vertex layout,
// bind group layouts). This complements Dawn's persistent on-disk cache and
// makes repeated preset/custom-material lookups allocation-free in regime.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>
#include <bamboo/gpu/Descriptors.hpp>

#include <cstdint>
#include <memory>

namespace bamboo::gpu {

struct PipelineCacheStats {
    uint64_t hits = 0;
    uint64_t misses = 0;
    uint64_t failures = 0;
    uint64_t entries = 0;
    uint64_t evictions = 0;
};

class PipelineCache {
public:
    PipelineCache() = default;

    // Returns a cached pipeline or creates it. An invalid shader or a failed
    // pipeline creation yields an invalid Pipeline with diagnostics; the
    // failure is cached too so repeated draws do not recompile it.
    Pipeline get_or_create(const PipelineDesc& desc);
    [[nodiscard]] PipelineCacheStats stats() const;
    void clear();
    [[nodiscard]] const GpuLimits& limits() const;

private:
    friend class Device;
    friend struct detail::Access;
    std::shared_ptr<detail::PipelineCacheHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

// Computes the stable pipeline key used by PipelineCache (exposed for tests
// and tooling). It hashes every field that affects the Dawn pipeline object.
[[nodiscard]] uint64_t pipeline_key_hash(const PipelineDesc& desc);

} // namespace bamboo::gpu
