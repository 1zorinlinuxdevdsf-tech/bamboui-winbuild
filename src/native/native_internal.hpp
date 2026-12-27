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
// Internal helpers shared between the NativeSurface implementation, the
// primitives converter and the C GPU command layer.

#include <bamboo/native/native_surface_c.h>

#include <cstdint>
#include <memory>
#include <string>

namespace bamboo {

namespace canvas { class Canvas2D; }
namespace gpu {
class CommandEncoder;
class Device;
class OffscreenTarget;
} // namespace gpu

namespace native::detail {

bool convert_primitives_to_canvas(const bamboo_native_primitive* primitives,
                                  uint32_t count, canvas::Canvas2D& canvas,
                                  std::string* error);

class GpuSession;

std::shared_ptr<GpuSession> create_gpu_session(const gpu::Device& device);
const bamboo_native_gpu_api* host_gpu_api_table();
bool gpu_session_begin_frame(GpuSession& session, gpu::CommandEncoder& encoder,
                             const gpu::OffscreenTarget& target,
                             uint64_t& encoder_handle, uint64_t& target_handle);
void gpu_session_end_frame(GpuSession& session);
const std::string& gpu_session_error(const GpuSession& session);
void gpu_session_clear_resources(GpuSession& session);

} // namespace native::detail
} // namespace bamboo
