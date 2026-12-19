#pragma once

#include <string>

namespace bamboo::gpu {

// Linux: while this object is alive, restricts the Vulkan loader to the ICD
// manifests that match the GPU driving the display server (the same idea as
// VK_LUNARG_direct_driver_loading in other toolkits). This prevents the
// loader from preloading every installed ICD on the first Vulkan call —
// lavapipe/libLLVM, proprietary NVIDIA, other vendor stacks — which otherwise
// costs tens of MiB of RSS and tens of milliseconds at startup even when the
// app renders on a completely different adapter.
//
// No-op on non-Linux, when the user has configured Vulkan loader selection
// via the standard environment variables, when BAMBOO_VULKAN_ICD=0, when the
// display GPU cannot be determined with confidence, or when no matching ICD
// manifest exists. Callers should still fall back to an unrestricted instance
// if instance/adapter creation fails while this scope is active.
class ScopedVulkanIcdSelection {
public:
    ScopedVulkanIcdSelection();
    ~ScopedVulkanIcdSelection();
    ScopedVulkanIcdSelection(const ScopedVulkanIcdSelection&) = delete;
    ScopedVulkanIcdSelection& operator=(const ScopedVulkanIcdSelection&) = delete;

    [[nodiscard]] bool active() const { return active_; }
    [[nodiscard]] const char* manifests() const { return manifests_.c_str(); }

private:
    bool active_ = false;
    bool locked_ = false;
    bool had_driver_files_ = false;
    bool had_icd_filenames_ = false;
    std::string old_driver_files_;
    std::string old_icd_filenames_;
    std::string manifests_;
};

} // namespace bamboo::gpu
