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

#include <bamboo/core/hot.hpp>

#include <bamboo_abi_hash.hpp>

#if defined(_WIN32) && !defined(__clang__) && !defined(__GNUC__)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace bamboo::hot {

const Config* config() {
#if defined(__GNUC__) || defined(__clang__)
    // Weak reference: null when the app was not built through BambooHot.cmake.
    return bamboo_hot_config ? bamboo_hot_config() : nullptr;
#elif defined(_WIN32)
    // MSVC has no weak symbols; the app's generated provider is exported from
    // the executable and resolved from its module.
    using ConfigFn = const Config* (*)();
    const HMODULE self = GetModuleHandleW(nullptr);
    const auto fn = self ? reinterpret_cast<ConfigFn>(
                               reinterpret_cast<void*>(
                                   GetProcAddress(self, "bamboo_hot_config")))
                         : nullptr;
    return fn ? fn() : nullptr;
#else
    return nullptr;
#endif
}

const char* abi_hash() { return BAMBOO_ABI_HASH; }

} // namespace bamboo::hot
