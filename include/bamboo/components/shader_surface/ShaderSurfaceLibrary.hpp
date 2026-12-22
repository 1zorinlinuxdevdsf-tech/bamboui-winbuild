#pragma once
// Embedded shader surface presets (shaders/surfaces/*.json + *.wgsl) with
// optional disk hot-reload, mirroring the animation Library contract.

#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::shadersurface {

class ShaderSurfaceLibrary {
public:
    void load(std::string_view asset_root = {});
    bool reload_if_changed();
    [[nodiscard]] const ShaderSurfaceManifest* find(std::string_view id) const;
    [[nodiscard]] std::vector<const ShaderSurfaceManifest*> presets() const;
    [[nodiscard]] uint64_t version() const { return m_version; }
    [[nodiscard]] size_t size() const { return m_presets.size(); }

private:
    struct DiskFile {
        std::string path{};
        std::string text{};
        std::string hash{};
    };
    [[nodiscard]] std::vector<DiskFile> scan() const;
    void apply(const std::vector<DiskFile>& files);

    std::map<std::string, ShaderSurfaceManifest, std::less<>> m_presets;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
    uint64_t m_version = 1;
};

// Process-wide library used by the component, renderer and tests.
ShaderSurfaceLibrary& library();
// Polls disk assets (at most once per second) and returns true when changed.
bool poll_assets(bool force = false);

} // namespace bamboo::shadersurface
