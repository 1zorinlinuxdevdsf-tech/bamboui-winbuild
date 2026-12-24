// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include "vulkan_icd.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#if defined(__linux__)

namespace bamboo::gpu {

namespace {

// Serializes the short window where we temporarily mutate the process
// environment and create the Dawn instance / request an adapter.
std::mutex& selection_mutex() {
    static std::mutex mutex;
    return mutex;
}

bool env_nonempty(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0';
}

// Environment variables that explicitly override driver/adapter/layer
// selection. Honour the user's setup and leave the full loader untouched.
bool has_loader_override() {
    static constexpr const char* kOverrides[] = {
        "VK_ICD_FILENAMES",
        "VK_DRIVER_FILES",
        "VK_ADD_DRIVER_FILES",
        "VK_LOADER_DRIVERS_SELECT",
        "VK_LOADER_DRIVERS_DISABLE",
        "VK_LOADER_SETTINGS_OVERRIDE",
        "VK_INSTANCE_LAYERS",
        "VK_LOADER_LAYERS_ENABLE",
        "VK_LOADER_LAYERS_DISABLE",
    };
    for (const char* name : kOverrides) {
        if (env_nonempty(name)) return true;
    }
    return false;
}

bool is_drm_card_name(std::string_view name) {
    constexpr std::string_view prefix = "card";
    if (name.size() <= prefix.size() || name.substr(0, prefix.size()) != prefix) return false;
    for (char c : name.substr(prefix.size())) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

std::string trim_ascii(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' ||
                          s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

// Returns the Linux DRM kernel driver names (i915, amdgpu, nvidia, ...) of
// every card that currently has a connected display connector.
std::vector<std::string> display_kernel_drivers() {
    namespace fs = std::filesystem;
    std::vector<std::string> drivers;

    std::error_code ec;
    const fs::path drm_dir("/sys/class/drm");
    if (!fs::is_directory(drm_dir, ec)) return drivers;

    std::vector<std::string> entries;
    for (fs::directory_iterator it(drm_dir, ec), end; !ec && it != end; it.increment(ec)) {
        entries.push_back(it->path().filename().string());
    }
    if (ec) return drivers;

    for (const std::string& entry : entries) {
        if (!is_drm_card_name(entry)) continue;

        const std::string connector_prefix = entry + "-";
        bool connected = false;
        for (const std::string& other : entries) {
            if (other.size() <= connector_prefix.size() ||
                other.compare(0, connector_prefix.size(), connector_prefix) != 0) {
                continue;
            }
            std::ifstream status(drm_dir / other / "status");
            std::string line;
            if (status && std::getline(status, line) && trim_ascii(line) == "connected") {
                connected = true;
                break;
            }
        }
        if (!connected) continue;

        std::error_code link_ec;
        const fs::path driver_link = drm_dir / entry / "device" / "driver";
        const fs::path driver_target = fs::canonical(driver_link, link_ec);
        if (link_ec || driver_target.empty()) return {};
        const std::string driver = driver_target.filename().string();
        if (driver.empty()) return {};
        drivers.push_back(driver);
    }

    std::sort(drivers.begin(), drivers.end());
    drivers.erase(std::unique(drivers.begin(), drivers.end()), drivers.end());
    return drivers;
}

const std::vector<std::string_view>* icd_prefixes_for_driver(std::string_view driver) {
    static const std::vector<std::string_view> intel = {"intel_icd", "intel_hasvk_icd"};
    static const std::vector<std::string_view> amd = {"radeon_icd", "amd_icd", "amd_pro_icd",
                                                      "amdgpu_icd"};
    static const std::vector<std::string_view> nvidia = {"nvidia_icd"};
    static const std::vector<std::string_view> nouveau = {"nouveau_icd"};
    static const std::vector<std::string_view> freedreno = {"freedreno_icd"};
    static const std::vector<std::string_view> panfrost = {"panfrost_icd"};
    static const std::vector<std::string_view> broadcom = {"broadcom_icd"};
    static const std::vector<std::string_view> asahi = {"asahi_icd"};
    static const std::vector<std::string_view> powervr = {"powervr_mesa_icd", "powervr_icd"};
    static const std::vector<std::string_view> virtio = {"virtio_icd"};
    static const std::vector<std::string_view> vmware = {"vmware_icd"};

    if (driver == "i915" || driver == "xe") return &intel;
    if (driver == "amdgpu" || driver == "radeon") return &amd;
    if (driver == "nvidia") return &nvidia;
    if (driver == "nouveau") return &nouveau;
    if (driver == "msm") return &freedreno;
    if (driver == "panfrost" || driver == "panthor") return &panfrost;
    if (driver == "v3d") return &broadcom;
    if (driver == "asahi") return &asahi;
    if (driver == "powervr") return &powervr;
    if (driver == "virtio_gpu") return &virtio;
    if (driver == "vmwgfx") return &vmware;
    return nullptr;
}

std::string flatpak_gl_triple() {
#if defined(__x86_64__)
    return "x86_64-linux-gnu";
#elif defined(__aarch64__)
    return "aarch64-linux-gnu";
#elif defined(__i386__)
    return "i386-linux-gnu";
#elif defined(__arm__)
    return "arm-linux-gnueabihf";
#elif defined(__riscv) && __riscv_xlen == 64
    return "riscv64-linux-gnu";
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    return "powerpc64le-linux-gnu";
#else
    return {};
#endif
}

bool is_xdg_path(const std::string& value) {
    return !value.empty() && value.front() == '/';
}

void push_icd_dir(std::vector<std::string>& dirs, const std::string& base) {
    static constexpr size_t kMaxDirs = 32;
    if (dirs.size() >= kMaxDirs || base.empty()) return;
    std::string dir = base;
    if (dir.back() != '/') dir += '/';
    dir += "vulkan/icd.d";
    if (std::find(dirs.begin(), dirs.end(), dir) == dirs.end()) {
        dirs.push_back(std::move(dir));
    }
}

std::vector<std::string> split_path_list(const char* value) {
    std::vector<std::string> out;
    if (!value) return out;
    std::string_view view(value);
    size_t start = 0;
    while (start <= view.size()) {
        size_t end = view.find(':', start);
        if (end == std::string_view::npos) end = view.size();
        std::string part(view.substr(start, end - start));
        if (!part.empty()) out.push_back(std::move(part));
        if (end == view.size()) break;
        start = end + 1;
    }
    return out;
}

std::vector<std::string> icd_search_dirs() {
    std::vector<std::string> dirs;
    const char* home_env = std::getenv("HOME");
    const std::string home = home_env && is_xdg_path(home_env) ? home_env : "";

    const char* xdg_config_home = std::getenv("XDG_CONFIG_HOME");
    if (xdg_config_home && is_xdg_path(xdg_config_home)) {
        push_icd_dir(dirs, xdg_config_home);
    } else if (!home.empty()) {
        push_icd_dir(dirs, home + "/.config");
    }

    const char* xdg_config_dirs = std::getenv("XDG_CONFIG_DIRS");
    std::vector<std::string> config_dirs = split_path_list(
        xdg_config_dirs && *xdg_config_dirs ? xdg_config_dirs : "/etc/xdg");
    bool added_config = false;
    for (const std::string& part : config_dirs) {
        if (!is_xdg_path(part)) continue;
        push_icd_dir(dirs, part);
        added_config = true;
    }
    if (!added_config) push_icd_dir(dirs, "/etc/xdg");
    push_icd_dir(dirs, "/etc");

    const char* xdg_data_home = std::getenv("XDG_DATA_HOME");
    if (xdg_data_home && is_xdg_path(xdg_data_home)) {
        push_icd_dir(dirs, xdg_data_home);
    } else if (!home.empty()) {
        push_icd_dir(dirs, home + "/.local/share");
    }

    const char* xdg_data_dirs = std::getenv("XDG_DATA_DIRS");
    std::vector<std::string> data_dirs = split_path_list(
        xdg_data_dirs && *xdg_data_dirs ? xdg_data_dirs : "/usr/local/share:/usr/share");
    bool added_data = false;
    for (const std::string& part : data_dirs) {
        if (!is_xdg_path(part)) continue;
        push_icd_dir(dirs, part);
        added_data = true;
    }
    if (!added_data) {
        push_icd_dir(dirs, "/usr/local/share");
        push_icd_dir(dirs, "/usr/share");
    }

    push_icd_dir(dirs, "/run/opengl-driver/share");
    const std::string triple = flatpak_gl_triple();
    if (!triple.empty()) push_icd_dir(dirs, "/usr/lib/" + triple + "/GL");
    return dirs;
}

bool manifest_matches(const std::string& name, const std::vector<std::string_view>& prefixes) {
    constexpr std::string_view suffix = ".json";
    if (name.size() <= suffix.size() ||
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return false;
    }
    for (std::string_view prefix : prefixes) {
        if (name.size() >= prefix.size() && name.compare(0, prefix.size(), prefix) == 0) {
            return true;
        }
    }
    return false;
}

// Returns colon-separated manifest paths for the connected display GPU(s), or
// an empty string when any doubt calls for the unrestricted loader path.
std::string discover_manifest_files() {
    namespace fs = std::filesystem;

    if (const char* explicit_icd = std::getenv("BAMBOO_VULKAN_ICD")) {
        if (*explicit_icd != '\0') {
            if (std::string_view(explicit_icd) == "0" ||
                std::string_view(explicit_icd) == "off") {
                return {};
            }
            return std::string(explicit_icd);
        }
    }

    if (has_loader_override()) return {};

    std::vector<std::string> drivers = display_kernel_drivers();
    if (drivers.empty()) return {};

    std::vector<std::string_view> prefixes;
    for (const std::string& driver : drivers) {
        const auto* mapped = icd_prefixes_for_driver(driver);
        if (!mapped) return {};
        for (std::string_view prefix : *mapped) {
            if (std::find(prefixes.begin(), prefixes.end(), prefix) == prefixes.end()) {
                prefixes.push_back(prefix);
            }
        }
    }
    if (prefixes.empty()) return {};

    constexpr size_t kMaxManifestFiles = 32;
    constexpr size_t kMaxManifests = 8;
    size_t manifests_seen = 0;
    std::vector<std::string> selected;
    for (const std::string& dir : icd_search_dirs()) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        std::vector<std::string> names;
        size_t entries_seen = 0;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (entries_seen++ >= 256) break;
            const std::string name = it->path().filename().string();
            if (!manifest_matches(name, prefixes)) continue;
            ++manifests_seen;
            if (manifests_seen > kMaxManifestFiles) return {};
            std::error_code file_ec;
            if (!fs::is_regular_file(it->path(), file_ec) || file_ec) continue;
            names.push_back(name);
        }
        std::sort(names.begin(), names.end());
        for (const std::string& name : names) {
            if (selected.size() >= kMaxManifests) return {};
            std::string path = dir;
            if (!path.empty() && path.back() != '/') path += '/';
            path += name;
            if (std::find(selected.begin(), selected.end(), path) == selected.end()) {
                selected.push_back(std::move(path));
            }
        }
    }
    if (selected.empty()) return {};
    std::string joined;
    for (const std::string& path : selected) {
        if (!joined.empty()) joined += ':';
        joined += path;
    }
    return joined;
}

} // namespace

ScopedVulkanIcdSelection::ScopedVulkanIcdSelection() {
    selection_mutex().lock();
    locked_ = true;

    manifests_ = discover_manifest_files();
    if (manifests_.empty()) return;

    if (const char* old = std::getenv("VK_DRIVER_FILES")) {
        had_driver_files_ = true;
        old_driver_files_ = old;
    }
    if (const char* old = std::getenv("VK_ICD_FILENAMES")) {
        had_icd_filenames_ = true;
        old_icd_filenames_ = old;
    }
    // Set both spellings: VK_DRIVER_FILES is the modern name, while older
    // Vulkan loaders only understand the deprecated VK_ICD_FILENAMES.
    if (::setenv("VK_DRIVER_FILES", manifests_.c_str(), 1) != 0) return;
    if (::setenv("VK_ICD_FILENAMES", manifests_.c_str(), 1) != 0) {
        if (had_driver_files_) {
            ::setenv("VK_DRIVER_FILES", old_driver_files_.c_str(), 1);
        } else {
            ::unsetenv("VK_DRIVER_FILES");
        }
        return;
    }
    active_ = true;
    BAMBOO_INFO("WebGPU: Vulkan ICDs limited to %s", manifests_.c_str());
}

ScopedVulkanIcdSelection::~ScopedVulkanIcdSelection() {
    if (active_) {
        if (had_driver_files_) {
            ::setenv("VK_DRIVER_FILES", old_driver_files_.c_str(), 1);
        } else {
            ::unsetenv("VK_DRIVER_FILES");
        }
        if (had_icd_filenames_) {
            ::setenv("VK_ICD_FILENAMES", old_icd_filenames_.c_str(), 1);
        } else {
            ::unsetenv("VK_ICD_FILENAMES");
        }
    }
    if (locked_) {
        locked_ = false;
        selection_mutex().unlock();
    }
}

} // namespace bamboo::gpu

#else

namespace bamboo::gpu {

ScopedVulkanIcdSelection::ScopedVulkanIcdSelection() = default;
ScopedVulkanIcdSelection::~ScopedVulkanIcdSelection() = default;

} // namespace bamboo::gpu

#endif
