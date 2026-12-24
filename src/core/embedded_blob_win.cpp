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
