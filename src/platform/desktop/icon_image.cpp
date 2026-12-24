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

#include <bamboo/platform/desktop/IconImage.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <vector>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include <stb_image.h>
#include <stb_image_write.h>
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace bamboo::desktop {
namespace {

struct Kernel {
    double radius = 3.0;

    static double sinc(double x) {
        if (std::fabs(x) < 1e-9) return 1.0;
        constexpr double kPi = 3.14159265358979323846;
        const double pix = kPi * x;
        return std::sin(pix) / pix;
    }

    double operator()(double x) const {
        if (std::fabs(x) >= radius) return 0.0;
        return sinc(x) * sinc(x / radius);
    }
};

void write_u16_le(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(std::uint8_t(v & 0xff));
    out.push_back(std::uint8_t((v >> 8) & 0xff));
}

void write_u32_le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(std::uint8_t(v & 0xff));
    out.push_back(std::uint8_t((v >> 8) & 0xff));
    out.push_back(std::uint8_t((v >> 16) & 0xff));
    out.push_back(std::uint8_t((v >> 24) & 0xff));
}

void write_u32_be(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(std::uint8_t((v >> 24) & 0xff));
    out.push_back(std::uint8_t((v >> 16) & 0xff));
    out.push_back(std::uint8_t((v >> 8) & 0xff));
    out.push_back(std::uint8_t(v & 0xff));
}

struct RowContrib {
    int left = 0;
    std::vector<double> weights;
};

void build_contributions(int src_size, int dst_size, std::vector<RowContrib>& out) {
    const double ratio = double(src_size) / double(dst_size);
    const double scale = ratio > 1.0 ? ratio : 1.0;
    const Kernel kernel;
    const double support = kernel.radius * scale;
    out.resize(std::size_t(dst_size));
    for (int dst = 0; dst < dst_size; ++dst) {
        const double center = (double(dst) + 0.5) * ratio - 0.5;
        const int left = int(std::ceil(center - support));
        const int right = int(std::floor(center + support));
        RowContrib contrib;
        contrib.left = left;
        contrib.weights.reserve(std::size_t(right - left + 1));
        double sum = 0.0;
        for (int i = left; i <= right; ++i) {
            const double w = kernel((double(i) - center) / scale);
            contrib.weights.push_back(w);
            sum += w;
        }
        if (std::fabs(sum) < 1e-12) sum = 1.0;
        for (double& w : contrib.weights) w /= sum;
        out[std::size_t(dst)] = std::move(contrib);
    }
}

void write_png_callback(void* context, void* data, int size) {
    if (!context || !data || size <= 0) return;
    auto* out = static_cast<std::vector<std::uint8_t>*>(context);
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    out->insert(out->end(), bytes, bytes + size);
}

} // namespace

bool decode_png_bitmap(const std::uint8_t* data, std::size_t size, IconBitmap& out,
                       std::string* error) {
    out = IconBitmap{};
    if (!data || size == 0 || size > std::size_t(std::numeric_limits<int>::max())) {
        if (error) *error = "empty or invalid PNG buffer";
        return false;
    }
    int width = 0, height = 0, channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(data, int(size), &width, &height, &channels, 4);
    if (!pixels || width <= 0 || height <= 0) {
        if (pixels) stbi_image_free(pixels);
        const char* reason = stbi_failure_reason();
        if (error) *error = std::string("PNG decode failed: ") + (reason ? reason : "unknown");
        return false;
    }
    const std::size_t count = std::size_t(width) * std::size_t(height) * 4u;
    out.width = width;
    out.height = height;
    out.rgba.assign(pixels, pixels + count);
    stbi_image_free(pixels);
    return true;
}

bool load_png_bitmap_file(const std::string& path, IconBitmap& out, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error) *error = "cannot open PNG: " + path;
        return false;
    }
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size <= 0) {
        if (error) *error = "empty PNG: " + path;
        return false;
    }
    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!file.read(reinterpret_cast<char*>(bytes.data()), size)) {
        if (error) *error = "cannot read PNG: " + path;
        return false;
    }
    std::string decode_error;
    if (!decode_png_bitmap(bytes.data(), bytes.size(), out, &decode_error)) {
        if (error) *error = path + ": " + decode_error;
        return false;
    }
    return true;
}

bool encode_png_bitmap(const IconBitmap& bitmap, std::vector<std::uint8_t>& out,
                       std::string* error) {
    out.clear();
    if (!bitmap.valid()) {
        if (error) *error = "invalid RGBA bitmap (dimensions/pixel count mismatch)";
        return false;
    }
    out.reserve(std::size_t(bitmap.width) * std::size_t(bitmap.height) / 2u + 1024u);
    const int ok = stbi_write_png_to_func(
        &write_png_callback, &out, bitmap.width, bitmap.height, 4, bitmap.rgba.data(),
        bitmap.width * 4);
    if (!ok || out.empty()) {
        if (error) *error = "PNG encode failed";
        return false;
    }
    return true;
}

IconBitmap resize_icon_bitmap(const IconBitmap& source, int size, std::string* error) {
    IconBitmap out;
    if (!source.valid()) {
        if (error) *error = "invalid source icon bitmap";
        return out;
    }
    if (size <= 0) {
        if (error) *error = "icon size must be positive";
        return out;
    }
    if (size == source.width && size == source.height) return source;

    const int src_w = source.width;
    const int src_h = source.height;
    const int dst_w = size;
    const int dst_h = size;

    std::vector<RowContrib> horiz;
    std::vector<RowContrib> vert;
    build_contributions(src_w, dst_w, horiz);
    build_contributions(src_h, dst_h, vert);

    // Working buffer: dst_w x src_h x 4 premultiplied float RGBA.
    std::vector<float> temp(std::size_t(dst_w) * std::size_t(src_h) * 4u, 0.0f);
    for (int y = 0; y < src_h; ++y) {
        const std::uint8_t* row = source.rgba.data() + std::size_t(y) * std::size_t(src_w) * 4u;
        for (int x = 0; x < dst_w; ++x) {
            const RowContrib& rc = horiz[std::size_t(x)];
            double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
            for (std::size_t k = 0; k < rc.weights.size(); ++k) {
                int sx = rc.left + int(k);
                if (sx < 0) sx = 0;
                if (sx >= src_w) sx = src_w - 1;
                const std::uint8_t* px = row + std::size_t(sx) * 4u;
                const double alpha = double(px[3]) / 255.0;
                const double w = rc.weights[k];
                r += double(px[0]) / 255.0 * alpha * w;
                g += double(px[1]) / 255.0 * alpha * w;
                b += double(px[2]) / 255.0 * alpha * w;
                a += alpha * w;
            }
            float* dst = temp.data() +
                         (std::size_t(y) * std::size_t(dst_w) + std::size_t(x)) * 4u;
            dst[0] = float(r);
            dst[1] = float(g);
            dst[2] = float(b);
            dst[3] = float(a);
        }
    }

    out.width = dst_w;
    out.height = dst_h;
    out.rgba.assign(std::size_t(dst_w) * std::size_t(dst_h) * 4u, 0);
    auto clamp_byte = [](double v) -> std::uint8_t {
        const double scaled = std::clamp(v, 0.0, 1.0) * 255.0;
        return static_cast<std::uint8_t>(std::lround(scaled));
    };
    for (int y = 0; y < dst_h; ++y) {
        const RowContrib& rc = vert[std::size_t(y)];
        for (int x = 0; x < dst_w; ++x) {
            double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
            for (std::size_t k = 0; k < rc.weights.size(); ++k) {
                int sy = rc.left + int(k);
                if (sy < 0) sy = 0;
                if (sy >= src_h) sy = src_h - 1;
                const float* px = temp.data() +
                                  (std::size_t(sy) * std::size_t(dst_w) + std::size_t(x)) * 4u;
                const double w = rc.weights[k];
                r += px[0] * w;
                g += px[1] * w;
                b += px[2] * w;
                a += px[3] * w;
            }
            const double out_a = std::clamp(a, 0.0, 1.0);
            const double inv = out_a > 1e-6 ? 1.0 / out_a : 0.0;
            std::uint8_t* dst = out.rgba.data() +
                                (std::size_t(y) * std::size_t(dst_w) + std::size_t(x)) * 4u;
            dst[0] = clamp_byte(r * inv);
            dst[1] = clamp_byte(g * inv);
            dst[2] = clamp_byte(b * inv);
            dst[3] = clamp_byte(out_a);
        }
    }
    return out;
}

std::vector<std::uint8_t> build_ico(const std::vector<IcoEntry>& entries,
                                    std::string* error) {
    if (entries.empty()) {
        if (error) *error = "ICO requires at least one image";
        return {};
    }
    if (entries.size() > 0xffffu) {
        if (error) *error = "ICO has too many images";
        return {};
    }
    std::vector<std::uint8_t> out;
    std::size_t total = 6u + 16u * entries.size();
    for (const auto& entry : entries) {
        if (entry.width <= 0 || entry.width > 256 || entry.height <= 0 ||
            entry.height > 256 || entry.width != entry.height) {
            if (error) *error = "ICO entries must be square and <= 256 px";
            return {};
        }
        if (entry.png.empty()) {
            if (error) *error = "ICO entry has empty PNG payload";
            return {};
        }
        total += entry.png.size();
    }
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        if (error) *error = "ICO is too large";
        return {};
    }
    out.reserve(total);
    write_u16_le(out, 0); // reserved
    write_u16_le(out, 1); // type: icon
    write_u16_le(out, std::uint16_t(entries.size()));
    std::uint32_t offset = std::uint32_t(6u + 16u * entries.size());
    for (const auto& entry : entries) {
        out.push_back(entry.width >= 256 ? std::uint8_t(0) : std::uint8_t(entry.width));
        out.push_back(entry.height >= 256 ? std::uint8_t(0) : std::uint8_t(entry.height));
        out.push_back(0); // color count
        out.push_back(0); // reserved
        write_u16_le(out, 1);  // planes
        write_u16_le(out, 32); // bits per pixel
        write_u32_le(out, std::uint32_t(entry.png.size()));
        write_u32_le(out, offset);
        offset += std::uint32_t(entry.png.size());
    }
    for (const auto& entry : entries) {
        out.insert(out.end(), entry.png.begin(), entry.png.end());
    }
    return out;
}

const char* icns_type_for_size(int size) {
    switch (size) {
    case 16: return "icp4";
    case 32: return "icp5";
    case 64: return "icp6";
    case 128: return "ic07";
    case 256: return "ic08";
    case 512: return "ic09";
    case 1024: return "ic10";
    default: return nullptr;
    }
}

std::vector<std::uint8_t> build_icns(const std::vector<IcnsEntry>& entries,
                                     std::string* error) {
    if (entries.empty()) {
        if (error) *error = "ICNS requires at least one image";
        return {};
    }
    std::size_t total = 8u;
    for (const auto& entry : entries) {
        if (entry.png.empty()) {
            if (error) *error = "ICNS entry has empty PNG payload";
            return {};
        }
        total += 8u + entry.png.size();
    }
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        if (error) *error = "ICNS is too large";
        return {};
    }
    std::vector<std::uint8_t> out;
    out.reserve(total);
    out.insert(out.end(), {'i', 'c', 'n', 's'});
    write_u32_be(out, std::uint32_t(total));
    for (const auto& entry : entries) {
        out.insert(out.end(), entry.type, entry.type + 4);
        write_u32_be(out, std::uint32_t(8u + entry.png.size()));
        out.insert(out.end(), entry.png.begin(), entry.png.end());
    }
    return out;
}

} // namespace bamboo::desktop
