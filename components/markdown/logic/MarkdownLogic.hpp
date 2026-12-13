#pragma once
#include <bamboo/components/markdown/MarkdownDocument.hpp>

#include <string>
#include <string_view>

namespace bamboo::markdown {

inline std::string_view detail_trim_left(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    return s;
}

namespace detail {

// Moves every range in the tree by `delta` bytes (a tail parsed on its own).
void shift_ranges(std::vector<Block>& blocks, uint32_t delta);

// Pixel size of an image file from its header (PNG, JPEG, GIF, WebP, BMP),
// cached by path. False when unreadable or unknown.
bool image_size(const std::string& path, int& width, int& height);

} // namespace detail
} // namespace bamboo::markdown