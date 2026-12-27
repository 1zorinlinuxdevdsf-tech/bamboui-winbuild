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

// Bad plugin fixture: returns an ABI-mismatched metadata version so the host
// loader's validation error path can be exercised without crashing.

#include <bamboo/native/native_surface_c.h>

extern "C" BAMBOO_NATIVE_PLUGIN_EXPORT bamboo_native_result
bamboo_native_plugin_query(uint32_t host_abi_version,
                           bamboo_native_plugin_metadata* out) {
    (void)host_abi_version;
    if (!out) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    out->struct_size = sizeof(bamboo_native_plugin_metadata);
    out->api_version = BAMBOO_NATIVE_ABI_VERSION + 1u;
    out->id = "bad_native_plugin";
    out->name = "Bad Plugin";
    out->version = "0.0.1";
    out->supported_modes = BAMBOO_NATIVE_MODE_PIXELS;
    out->api = nullptr;
    return BAMBOO_NATIVE_OK;
}
