#include "module.hpp"

#include <bamboo/core/hot.hpp>
#include <bamboo/core/log.hpp>

#include <cstring>
#include <dlfcn.h>

namespace bamboo::hot {
namespace {

template <typename Fn>
Fn resolve(void* handle, const char* symbol) {
    return reinterpret_cast<Fn>(dlsym(handle, symbol));
}

} // namespace

std::unique_ptr<Module> Module::load(const std::string& file, std::string* error) {
    const auto fail = [error, &file](std::string message) -> std::unique_ptr<Module> {
        if (error) *error = std::move(message);
        BAMBOO_ERROR("hot: %s (%s)", error ? error->c_str() : "load failed", file.c_str());
        return nullptr;
    };

    // RTLD_LOCAL keeps a generation's symbols private; RTLD_NOW surfaces a
    // missing dependency here instead of during the first frame.
    void* handle = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        const char* detail = dlerror();
        return fail(std::string("dlopen: ") + (detail ? detail : "unknown error"));
    }

    std::unique_ptr<Module> module(new Module());
    module->m_handle = handle;
    module->m_file = file;

    const auto abi = resolve<AbiFn>(handle, kSymbolAbi);
    const auto frame = resolve<FrameFn>(handle, kSymbolFrame);
    module->m_install = resolve<InstallFn>(handle, kSymbolInstall);
    module->m_build = resolve<BuildFn>(handle, kSymbolBuild);
    // Optional: the app describing the window and the theme it wants.
    module->m_window = resolve<WindowFn>(handle, kSymbolWindow);
    module->m_theme = resolve<ThemeFn>(handle, kSymbolTheme);

    if (!abi || !frame || !module->m_install || !module->m_build) {
        return fail("module does not implement the hot contract");
    }

    // The module and the host must agree on every public type they exchange.
    // Recompiling the core while the window runs changes this string, and the
    // right answer then is "restart", not a crash inside a vtable.
    if (std::strcmp(abi(), abi_hash()) != 0) {
        return fail(std::string("ABI mismatch: module ") + abi() + ", host " + abi_hash());
    }

    if (frame() != static_cast<const void*>(&detail::frame())) {
        return fail("module linked a second copy of the core");
    }

    return module;
}

Module::~Module() {
    if (m_handle) dlclose(m_handle);
    m_handle = nullptr;
    m_build = nullptr;
    m_install = nullptr;
    m_window = nullptr;
    m_theme = nullptr;
}

} // namespace bamboo::hot
