#pragma once
// Data-driven Scene3D presets (scenes/*.json) validated/embedded by
// cmake/BambooShaders.cmake, with optional disk hot reload.

#include <bamboo/scene3d/Scene3D.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::scene3d {

std::optional<Scene3D> load_scene_json(std::string_view json, std::string* error = nullptr,
                                       std::string_view source_path = {});

class SceneLibrary {
public:
    void load(std::string_view asset_root = {});
    bool reload_if_changed();
    [[nodiscard]] const Scene3D* find(std::string_view id) const;
    [[nodiscard]] std::vector<const Scene3D*> scenes() const;
    [[nodiscard]] uint64_t version() const { return m_version; }
    [[nodiscard]] size_t size() const { return m_scenes.size(); }

private:
    struct DiskFile {
        std::string path{};
        std::string text{};
        std::string hash{};
    };
    [[nodiscard]] std::vector<DiskFile> scan() const;
    void apply(const std::vector<DiskFile>& files);

    std::map<std::string, Scene3D, std::less<>> m_scenes;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
    uint64_t m_version = 1;
};

SceneLibrary& library();
bool poll_assets(bool force = false);

} // namespace bamboo::scene3d
