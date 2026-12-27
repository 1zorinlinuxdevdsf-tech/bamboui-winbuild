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

#include <bamboo/native/NativeModule.hpp>

#include <cstring>
#include <string>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dlfcn.h>
#endif

namespace bamboo::native {

const char* to_string(NativeSurfaceMode mode) {
    switch (mode) {
        case NativeSurfaceMode::Auto: return "auto";
        case NativeSurfaceMode::Pixels: return "pixels";
        case NativeSurfaceMode::SharedTexture: return "shared_texture";
        case NativeSurfaceMode::Primitives: return "primitives";
        case NativeSurfaceMode::GpuCommands: return "gpu_commands";
    }
    return "unknown";
}

uint32_t native_mode_flag(NativeSurfaceMode mode) {
    switch (mode) {
        case NativeSurfaceMode::Pixels: return BAMBOO_NATIVE_MODE_PIXELS;
        case NativeSurfaceMode::SharedTexture: return BAMBOO_NATIVE_MODE_SHARED_TEXTURE;
        case NativeSurfaceMode::Primitives: return BAMBOO_NATIVE_MODE_PRIMITIVES;
        case NativeSurfaceMode::GpuCommands: return BAMBOO_NATIVE_MODE_GPU_COMMANDS;
        case NativeSurfaceMode::Auto: return BAMBOO_NATIVE_MODE_NONE;
    }
    return BAMBOO_NATIVE_MODE_NONE;
}

bool ModuleMetadata::supports(NativeSurfaceMode mode) const {
    const uint32_t flag = native_mode_flag(mode);
    return flag != 0 && (supported_modes & flag) != 0;
}

namespace detail {

struct ModuleHandle {
    void* library = nullptr;
    std::string path{};
    std::string error{};
    ModuleMetadata metadata{};
    const bamboo_native_plugin_api* api = nullptr;

    ~ModuleHandle() {
#if defined(_WIN32)
        if (library) FreeLibrary(static_cast<HMODULE>(library));
#else
        if (library) dlclose(library);
#endif
    }
};

namespace {

void set_error_impl(std::string* error, const std::string& message) {
    if (error) *error = message;
}

std::string copy_c_string(const char* value, const char* fallback = "") {
    if (!value) return fallback ? std::string(fallback) : std::string();
    return std::string(value);
}

std::string system_loader_error() {
#if defined(_WIN32)
    return "LoadLibrary failed (win32 error " + std::to_string(GetLastError()) + ")";
#else
    const char* err = dlerror();
    return err ? std::string(err) : std::string("dlopen failed");
#endif
}

void* open_library(const std::string& path, std::string& error) {
#if defined(_WIN32)
    HMODULE module = LoadLibraryA(path.c_str());
    if (!module) {
        error = "cannot load native plugin '" + path + "': " + system_loader_error();
        return nullptr;
    }
    return module;
#else
    dlerror();
    void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        error = "cannot load native plugin '" + path + "': " + system_loader_error();
        return nullptr;
    }
    return handle;
#endif
}

bamboo_native_plugin_query_fn resolve_query(void* library, std::string& error) {
#if defined(_WIN32)
    FARPROC proc = GetProcAddress(static_cast<HMODULE>(library),
                                  BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL);
    if (!proc) {
        error = "native plugin has no symbol " + std::string(BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL);
        return nullptr;
    }
    return reinterpret_cast<bamboo_native_plugin_query_fn>(proc);
#else
    dlerror();
    void* sym = dlsym(library, BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL);
    if (!sym) {
        error = "native plugin has no symbol " + std::string(BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL);
        return nullptr;
    }
    return reinterpret_cast<bamboo_native_plugin_query_fn>(sym);
#endif
}

} // namespace

} // namespace detail

NativeModule::NativeModule(std::shared_ptr<detail::ModuleHandle> handle)
    : m_handle(std::move(handle)) {}

std::shared_ptr<NativeModule> NativeModule::load(const std::string& path,
                                                  std::string* error) {
    if (path.empty()) {
        detail::set_error_impl(error, "native module: path is empty");
        return nullptr;
    }
    auto handle = std::make_shared<detail::ModuleHandle>();
    handle->path = path;
    handle->library = detail::open_library(path, handle->error);
    if (!handle->library) {
        detail::set_error_impl(error, handle->error);
        return nullptr;
    }

    detail::ModuleHandle* raw = handle.get();
    bamboo_native_plugin_query_fn query = detail::resolve_query(handle->library, raw->error);
    if (!query) {
        // Release the library before destroying the handle (closes on dtor).
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }

    bamboo_native_plugin_metadata meta{};
    meta.struct_size = sizeof(meta);
    meta.api_version = BAMBOO_NATIVE_ABI_VERSION;
    bamboo_native_result result = BAMBOO_NATIVE_ERROR_INTERNAL;
    try {
        result = query(BAMBOO_NATIVE_ABI_VERSION, &meta);
    } catch (...) {
        raw->error = "native plugin query threw a C++ exception";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (result != BAMBOO_NATIVE_OK) {
        raw->error = "native plugin query failed with result " + std::to_string(int(result));
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    const size_t required_meta = offsetof(bamboo_native_plugin_metadata, api) +
                                 sizeof(meta.api);
    if (meta.struct_size < required_meta) {
        raw->error = "native plugin metadata struct_size is smaller than ABI requires";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (meta.api_version != BAMBOO_NATIVE_ABI_VERSION) {
        raw->error = "native plugin metadata ABI mismatch (plugin " +
                     std::to_string(meta.api_version) + ", host " +
                     std::to_string(BAMBOO_NATIVE_ABI_VERSION) + ")";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (!meta.api) {
        raw->error = "native plugin metadata returned a null API table";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    const bamboo_native_plugin_api* api = meta.api;
    if (api->struct_size < sizeof(bamboo_native_plugin_api)) {
        raw->error = "native plugin API table struct_size is smaller than ABI requires";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (api->api_version != BAMBOO_NATIVE_ABI_VERSION) {
        raw->error = "native plugin API table ABI mismatch (plugin " +
                     std::to_string(api->api_version) + ", host " +
                     std::to_string(BAMBOO_NATIVE_ABI_VERSION) + ")";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (!api->create || !api->destroy || !api->paint) {
        raw->error = "native plugin API table is missing create/destroy/paint";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    const uint32_t valid_modes = BAMBOO_NATIVE_MODE_PIXELS | BAMBOO_NATIVE_MODE_SHARED_TEXTURE |
                                 BAMBOO_NATIVE_MODE_PRIMITIVES |
                                 BAMBOO_NATIVE_MODE_GPU_COMMANDS;
    if ((meta.supported_modes & valid_modes) == 0 ||
        (meta.supported_modes & ~valid_modes) != 0) {
        raw->error = "native plugin metadata has invalid supported_modes bitmask";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }
    if (!meta.id || !*meta.id) {
        raw->error = "native plugin metadata is missing id";
        detail::set_error_impl(error, raw->error);
        return nullptr;
    }

    raw->api = api;
    raw->metadata.id = detail::copy_c_string(meta.id);
    raw->metadata.name = detail::copy_c_string(meta.name, raw->metadata.id.c_str());
    raw->metadata.version = detail::copy_c_string(meta.version, "0.0.0");
    raw->metadata.description = detail::copy_c_string(meta.description);
    raw->metadata.api_version = meta.api_version;
    raw->metadata.supported_modes = meta.supported_modes;
    raw->metadata.supported_texture_kinds = meta.supported_texture_kinds;
    raw->metadata.supported_fence_kinds = meta.supported_fence_kinds;
    raw->metadata.flags = meta.flags;
    return std::shared_ptr<NativeModule>(new NativeModule(handle));
}

bool NativeModule::valid() const {
    return m_handle && m_handle->library && m_handle->api;
}

const std::string& NativeModule::path() const {
    static const std::string empty;
    return m_handle ? m_handle->path : empty;
}

const ModuleMetadata& NativeModule::metadata() const {
    static const ModuleMetadata empty{};
    return m_handle ? m_handle->metadata : empty;
}

const std::string& NativeModule::error() const {
    static const std::string empty;
    return m_handle ? m_handle->error : empty;
}

const bamboo_native_plugin_api* NativeModule::plugin_api() const {
    return m_handle ? m_handle->api : nullptr;
}

void NativeModule::unload() { m_handle.reset(); }

} // namespace bamboo::native
