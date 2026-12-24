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

#include <cstddef>

// Embedded binary assets for native Windows builds. The GNU .s/.incbin
// embedding used elsewhere is not understood by MSVC, so native Windows
// embeds the same blobs as RT_RCDATA resources and reads them back here.
namespace bamboo::detail {

struct EmbeddedBlob {
    const unsigned char* data = nullptr;
    std::size_t size = 0;
};

// Keep in sync with the resource IDs written by CMakeLists.txt.
constexpr int kEmbeddedBlobAtlas = 1001;
constexpr int kEmbeddedBlobFont = 1002;
constexpr int kEmbeddedBlobMono = 1003;
constexpr int kEmbeddedBlobLilex = 1004;
constexpr int kEmbeddedBlobLilexBold = 1005;
constexpr int kEmbeddedBlobLilexItalic = 1006;
constexpr int kEmbeddedBlobLilexBoldItalic = 1007;

EmbeddedBlob embedded_blob(int id);

} // namespace bamboo::detail
