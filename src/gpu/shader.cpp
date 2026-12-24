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

#include "internal.hpp"

#include <bamboo/core/log.hpp>

#include <cstdio>
#include <sstream>

namespace bamboo::gpu {

namespace {

std::string diagnostics_text(const wgpu::ShaderModule& module, wgpu::Instance instance,
                             uint32_t max_messages, bool& has_error) {
    has_error = false;
    std::string out;
    if (!module) return out;
    bool done = false;
    wgpu::CompilationInfoRequestStatus status = wgpu::CompilationInfoRequestStatus::Success;
    std::vector<wgpu::CompilationMessage> copy;
    auto future = module.GetCompilationInfo(
        wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::CompilationInfoRequestStatus s, const wgpu::CompilationInfo* info) {
            status = s;
            if (info && info->messages) {
                copy.assign(info->messages, info->messages + info->messageCount);
            }
            done = true;
        });
    if (instance) {
        instance.WaitAny(future, UINT64_MAX);
    } else {
        // Without an instance we cannot wait for the async request; Dawn
        // has already validated the WGSL synchronously when creating the
        // module in practice, so an empty report is the safe fallback.
    }
    (void)status;
    if (!done) return out;
    uint32_t emitted = 0;
    for (const wgpu::CompilationMessage& message : copy) {
        const bool error = message.type == wgpu::CompilationMessageType::Error;
        if (error) has_error = true;
        if (emitted >= max_messages) continue;
        ++emitted;
        const std::string_view text(message.message);
        const char* kind = error ? "error"
                                 : (message.type == wgpu::CompilationMessageType::Warning
                                        ? "warning"
                                        : "info");
        out += kind;
        out += ":";
        out += std::to_string(message.lineNum);
        out += ":";
        out += std::to_string(message.linePos);
        out += ": ";
        out.append(text.data(), text.size());
        out += "\n";
    }
    if (copy.size() > max_messages) {
        out += "... " + std::to_string(copy.size() - max_messages) + " more message(s)\n";
    }
    return out;
}

} // namespace

ShaderModule Device::compile_shader(const ShaderDesc& desc) const {
    ShaderModule out;
    if (!valid()) return out;
    auto handle = std::make_shared<detail::ShaderModuleHandle>();
    handle->label = desc.label;
    handle->source = desc.wgsl;
    handle->source_hash = detail::fnv1a(desc.wgsl.data(), desc.wgsl.size());

    wgpu::ShaderSourceWGSL wgsl{};
    wgsl.code = wgpu::StringView(desc.wgsl);
    wgpu::ShaderModuleDescriptor sd{};
    sd.nextInChain = &wgsl;
    sd.label = desc.label.c_str();
    wgpu::ShaderModule module = state_->device.CreateShaderModule(&sd);
    if (!module) {
        handle->valid = false;
        handle->diagnostics = "gpu: CreateShaderModule returned null";
        out.handle_ = handle;
        out.owner_ = state_;
        BAMBOO_ERROR("gpu: shader '%s' failed to create: %s", desc.label.c_str(),
                     handle->diagnostics.c_str());
        return out;
    }

    bool has_error = false;
    handle->diagnostics = diagnostics_text(module, state_->instance,
                                           state_->limits.max_shader_diagnostics,
                                           has_error);
    // A shader with only warnings is usable; any Error makes it invalid. If
    // the backend gave no diagnostics at all, trust the returned module.
    handle->valid = !has_error;
    if (!handle->valid) {
        handle->module = nullptr;
        if (handle->diagnostics.empty()) handle->diagnostics = "WGSL compilation failed\n";
        BAMBOO_ERROR("gpu: shader '%s' failed to compile:\n%s", desc.label.c_str(),
                     handle->diagnostics.c_str());
    } else {
        handle->module = module;
        if (!handle->diagnostics.empty()) {
            BAMBOO_WARN("gpu: shader '%s' warnings:\n%s", desc.label.c_str(),
                        handle->diagnostics.c_str());
        }
    }
    out.handle_ = handle;
    out.owner_ = state_;
    return out;
}

} // namespace bamboo::gpu
