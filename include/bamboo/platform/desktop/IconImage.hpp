#pragma once
// PNG decode/encode, high-quality icon resizing and ICO/ICNS container builders.
// Shared by libbamboo (runtime icon install + embedded identity decode) and the
// build-time bamboo_iconpack tool.

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace bamboo::desktop {

bool decode_png_bitmap(const std::uint8_t* data, std::size_t size, IconBitmap& out,
                       std::string* error = nullptr);
bool load_png_bitmap_file(const std::string& path, IconBitmap& out,
                          std::string* error = nullptr);
bool encode_png_bitmap(const IconBitmap& bitmap, std::vector<std::uint8_t>& out,
                       std::string* error = nullptr);

// Quality resize (Lanczos3, premultiplied alpha). Returns invalid bitmap on error.
IconBitmap resize_icon_bitmap(const IconBitmap& source, int size,
                              std::string* error = nullptr);

struct IcoEntry {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> png;
};
std::vector<std::uint8_t> build_ico(const std::vector<IcoEntry>& entries,
                                    std::string* error = nullptr);

struct IcnsEntry {
    char type[4] = {'i', 'c', '0', '7'};
    std::vector<std::uint8_t> png;
};
std::vector<std::uint8_t> build_icns(const std::vector<IcnsEntry>& entries,
                                     std::string* error = nullptr);
// Maps a square pixel size to the standard PNG-based ICNS OSType, or null.
[[nodiscard]] const char* icns_type_for_size(int size);

} // namespace bamboo::desktop
