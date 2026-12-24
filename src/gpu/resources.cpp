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

namespace bamboo::gpu {

bool Buffer::valid() const { return handle_ && bool(handle_->buffer); }
uint64_t Buffer::size() const { return handle_ ? handle_->size : 0; }

bool Texture::valid() const { return handle_ && bool(handle_->texture); }
uint32_t Texture::width() const { return handle_ ? handle_->width : 0; }
uint32_t Texture::height() const { return handle_ ? handle_->height : 0; }
TextureFormat Texture::format() const {
    return handle_ ? handle_->format : TextureFormat::RGBA8Unorm;
}

bool TextureView::valid() const { return handle_ && bool(handle_->view); }

bool Sampler::valid() const { return handle_ && bool(handle_->sampler); }

bool ShaderModule::valid() const { return handle_ && handle_->valid; }
const std::string& ShaderModule::diagnostics() const {
    static const std::string empty;
    return handle_ ? handle_->diagnostics : empty;
}
const std::string& ShaderModule::label() const {
    static const std::string empty;
    return handle_ ? handle_->label : empty;
}
uint64_t ShaderModule::source_hash() const { return handle_ ? handle_->source_hash : 0; }
const std::string& ShaderModule::source() const {
    static const std::string empty;
    return handle_ ? handle_->source : empty;
}

bool BindGroupLayout::valid() const { return handle_ && bool(handle_->layout); }

bool BindGroup::valid() const { return handle_ && bool(handle_->group); }

bool Pipeline::valid() const { return handle_ && handle_->valid; }
const std::string& Pipeline::diagnostics() const {
    static const std::string empty;
    return handle_ ? handle_->diagnostics : empty;
}

} // namespace bamboo::gpu
