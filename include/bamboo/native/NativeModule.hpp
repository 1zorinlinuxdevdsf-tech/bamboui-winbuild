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

#pragma once
// RAII loader for BamboUI native surface plugins (.so/.dll/.dylib). The module
// exports bamboo_native_plugin_query(abi_version, metadata*) and returns a
// plugin-owned POD function table; no C++ object crosses the library boundary.

#include <bamboo/native/native_surface_c.h>

#include <cstdint>
#include <memory>
#include <string>

namespace bamboo::native {

enum class NativeSurfaceMode : uint8_t {
    Auto = 0,
    Pixels,
    SharedTexture,
    Primitives,
    GpuCommands,
};

[[nodiscard]] const char* to_string(NativeSurfaceMode mode);
[[nodiscard]] uint32_t native_mode_flag(NativeSurfaceMode mode);

struct ModuleMetadata {
    std::string id{};
    std::string name{};
    std::string version{};
    std::string description{};
    uint32_t api_version = 0;
    uint32_t supported_modes = 0;
    uint32_t supported_texture_kinds = 0;
    uint32_t supported_fence_kinds = 0;
    uint32_t flags = 0;

    [[nodiscard]] bool supports(NativeSurfaceMode mode) const;
};

namespace detail {
struct ModuleHandle;
}

class NativeModule {
public:
    NativeModule() = default;
    NativeModule(const NativeModule&) = default;
    NativeModule& operator=(const NativeModule&) = default;
    NativeModule(NativeModule&&) noexcept = default;
    NativeModule& operator=(NativeModule&&) noexcept = default;

    // Loads a plugin with RTLD_NOW | RTLD_LOCAL (LoadLibraryA on Windows),
    // resolves bamboo_native_plugin_query and validates ABI/struct_size.
    // Returns null and fills error on any failure (missing file, missing
    // symbol, query error, ABI/version mismatch, incomplete API table).
    [[nodiscard]] static std::shared_ptr<NativeModule> load(const std::string& path,
                                                            std::string* error = nullptr);

    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }
    [[nodiscard]] const std::string& path() const;
    [[nodiscard]] const ModuleMetadata& metadata() const;
    [[nodiscard]] const std::string& error() const;
    // Opaque plugin C API table. Valid while a NativeModule copy exists.
    [[nodiscard]] const bamboo_native_plugin_api* plugin_api() const;

    // Drops this handle's reference. The shared library stays loaded until
    // every NativeSurface (and NativeModule copy) using it is destroyed, so
    // unload() is always safe even while surfaces are alive.
    void unload();

private:
    explicit NativeModule(std::shared_ptr<detail::ModuleHandle> handle);
    std::shared_ptr<detail::ModuleHandle> m_handle{};
};

} // namespace bamboo::native
