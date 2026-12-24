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
