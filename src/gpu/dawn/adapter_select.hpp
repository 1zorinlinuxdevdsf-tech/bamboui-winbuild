#pragma once
#include <dawn/webgpu_cpp.h>

#include <string>

namespace bamboo::gpu {

// Requests the startup adapter with the platform GPU-selection policy.
//
// Linux keeps its Vulkan ICD scoping around this call (ScopedVulkanIcdSelection)
// and, as before, asks Dawn for a HighPerformance adapter. On Windows the
// adapter is chosen from DXGI descriptions without creating a D3D12 device on
// each candidate, preferring the hardware GPU that drives the primary display
// (like the Linux display-GPU ICD match). BAMBOO_GPU_ADAPTER (or
// WGPU_ADAPTER_NAME) pins an adapter by case-insensitive name substring and
// BAMBOO_GPU_POWER (or WGPU_POWER_PREF: high/low/none) overrides the default
// order. WARP is requested only when no hardware adapter exists or it was
// pinned explicitly. The selected DXGI LUID is then handed to Dawn so only that
// adapter is probed.
//
// `quiet` suppresses the error log when no adapter is available (used while a
// restricted Linux ICD attempt is expected to be retried). `chosen` optionally
// receives the descriptor of the selected adapter and why it was picked.
bool request_best_adapter(wgpu::Instance& instance, wgpu::Adapter& out, bool quiet = false,
                          const char* log_tag = "WebGPU", std::string* chosen = nullptr);

} // namespace bamboo::gpu
