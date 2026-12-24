#include "embedded_blob.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace bamboo::detail {
namespace {

HMODULE this_module() {
    HMODULE module = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    GetModuleHandleExW(flags, reinterpret_cast<LPCWSTR>(&this_module), &module);
    return module;
}

} // namespace

EmbeddedBlob embedded_blob(int id) {
    HMODULE module = this_module();
    if (!module) return {};
    const HRSRC resource =
        FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (!resource) return {};
    const DWORD size = SizeofResource(module, resource);
    const HGLOBAL data = LoadResource(module, resource);
    if (!data || size == 0) return {};
    const void* bytes = LockResource(data);
    if (!bytes) return {};
    return {static_cast<const unsigned char*>(bytes), static_cast<std::size_t>(size)};
}

} // namespace bamboo::detail

#endif
