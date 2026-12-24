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

#include "text_internal.hpp"

#if defined(BAMBOO_EMBEDDED_RESOURCES)
#include "../core/embedded_blob.hpp"
#endif

#include <bamboo/core/log.hpp>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include FT_LCD_FILTER_H
#include FT_OUTLINE_H
#include FT_TRUETYPE_TABLES_H
#include FT_TRUETYPE_IDS_H
#include FT_SFNT_NAMES_H
#include FT_MULTIPLE_MASTERS_H

#include <hb-ft.h>
#include <hb-ot.h>
#include <hb.h>
#include <stb_image.h>

#include <unicode/utf8.h>

#include <bit>
#include <fstream>
#include <iterator>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <cctype>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>

// Embedded by the build (bamboo_font_blob.o): libbamboo.so carries the default
// font, so it does not depend on assets next to the executable.
extern "C" {
extern const unsigned char bamboo_font_start[];
extern const unsigned char bamboo_font_end[];
// Embedded mono chain: Obel Mono (editor default) + Lilex fallbacks.
extern const unsigned char bamboo_mono_start[];
extern const unsigned char bamboo_mono_end[];
extern const unsigned char bamboo_lilex_start[];
extern const unsigned char bamboo_lilex_end[];
extern const unsigned char bamboo_lilex_bold_start[];
extern const unsigned char bamboo_lilex_bold_end[];
extern const unsigned char bamboo_lilex_italic_start[];
extern const unsigned char bamboo_lilex_italic_end[];
extern const unsigned char bamboo_lilex_bold_italic_start[];
extern const unsigned char bamboo_lilex_bold_italic_end[];
}

namespace bamboo::txt {

namespace {

// ---- CBDT strike decoding (vendored FreeType has no CBDT load path) ----
// Noto Color Emoji & friends ship PNG strikes in CBDT; we decode them via
// stb_image (already vendored) instead of relying on FT_LOAD_COLOR.

struct CbdtTables {
    uint32_t cblc = 0;
    uint32_t cbdt = 0;
};

bool sfnt_table_offset(const std::string& bytes, const char* tag, uint32_t& out_offset) {
    auto u16 = [&](size_t at) -> uint32_t {
        return (uint32_t(static_cast<unsigned char>(bytes[at])) << 8) |
               uint32_t(static_cast<unsigned char>(bytes[at + 1]));
    };
    auto u32 = [&](size_t at) -> uint32_t {
        return (u16(at) << 16) | u16(at + 2);
    };
    size_t base = 0;
    if (bytes.size() >= 12 && bytes.compare(0, 4, "ttcf") == 0) {
        base = u32(12);
    }
    if (base + 12 > bytes.size()) return false;
    const uint32_t count = u16(base + 4);
    for (uint32_t i = 0; i < count; ++i) {
        const size_t at = base + 12 + size_t(i) * 16;
        if (at + 16 > bytes.size()) return false;
        if (bytes.compare(at, 4, tag) == 0) {
            out_offset = u32(at + 8);
            return true;
        }
    }
    return false;
}

uint16_t be16(const std::string& s, size_t at) {
    return uint16_t((uint32_t(static_cast<unsigned char>(s[at])) << 8) |
                    uint32_t(static_cast<unsigned char>(s[at + 1])));
}

uint32_t be32(const std::string& s, size_t at) {
    return (uint32_t(be16(s, at)) << 16) | uint32_t(be16(s, at + 2));
}

// Decodes one CBDT glyph (imageFormat 17/18/19, indexFormat 1) to
// premultiplied RGBA. Metrics come from the glyph header when present.
bool decode_cbdt_glyph(const std::string& file, uint32_t glyph_id, float requested_px,
                       GlyphBitmap& out) {
    uint32_t cblc = 0;
    uint32_t cbdt = 0;
    if (!sfnt_table_offset(file, "CBLC", cblc) || !sfnt_table_offset(file, "CBDT", cbdt)) {
        return false;
    }
    if (cblc + 8 > file.size()) return false;
    const uint32_t num_sizes = be32(file, cblc + 4);

    for (uint32_t strike = 0; strike < num_sizes; ++strike) {
        const size_t record = size_t(cblc) + 8 + size_t(strike) * 48;
        if (record + 48 > file.size()) return false;
        const uint32_t sub_array_offset = be32(file, record);
        const uint32_t num_subs = be32(file, record + 8);

        for (uint32_t sub = 0; sub < num_subs; ++sub) {
            const size_t entry_at = size_t(cblc) + sub_array_offset + size_t(sub) * 8;
            if (entry_at + 8 > file.size()) return false;
            const uint32_t first_glyph = be16(file, entry_at);
            const uint32_t last_glyph = be16(file, entry_at + 2);
            if (glyph_id < first_glyph || glyph_id > last_glyph) continue;
            const uint32_t add_offset = be32(file, entry_at + 4);
            const size_t header_at = size_t(cblc) + sub_array_offset + add_offset;
            if (header_at + 8 > file.size()) return false;
            const uint16_t index_format = be16(file, header_at);
            const uint16_t image_format = be16(file, header_at + 2);
            const uint32_t image_data_offset = be32(file, header_at + 4);
            if (index_format != 1) return false;

            const size_t array_at = header_at + 8;
            const size_t entry_index = glyph_id - first_glyph;
            if (array_at + (entry_index + 1) * 4 > file.size()) return false;
            const uint32_t rel_offset = be32(file, array_at + entry_index * 4);
            size_t at = size_t(cbdt) + image_data_offset + rel_offset;
            if (at + 2 > file.size()) return false;

            int metrics_size = 0;
            float bearing_x = 0.0f;
            float bearing_y = 0.0f;
            if (image_format == 17) {
                metrics_size = 5;
            } else if (image_format == 18) {
                metrics_size = 8;
            } else if (image_format != 19) {
                return false;
            }
            if (at + size_t(metrics_size) + 4 > file.size()) return false;
            const uint8_t* m = reinterpret_cast<const uint8_t*>(file.data()) + at;
            if (image_format == 17) {
                bearing_x = float(int8_t(m[2]));
                bearing_y = float(int8_t(m[3]));
            } else if (image_format == 18) {
                bearing_x = float(int8_t(m[2]));
                bearing_y = float(int8_t(m[3]));
            }
            at += size_t(metrics_size);
            const uint32_t png_len = be32(file, at);
            at += 4;
            if (at + png_len > file.size() || png_len == 0) return false;

            int w = 0, h = 0, comp = 0;
            unsigned char* pixels = stbi_load_from_memory(
                reinterpret_cast<const unsigned char*>(file.data()) + at, int(png_len), &w, &h,
                &comp, 4);
            if (!pixels || w <= 0 || h <= 0) return false;
            // Downscale oversized strikes to the requested raster size (box
            // filter over straight RGBA, premultiply after): atlas pressure
            // drops ~9x for typical emoji sizes and scale_factor stays 1.
            float downscale = 1.0f;
            if (requested_px > 0.0f && float(h) > requested_px * 1.5f) {
                downscale = requested_px / float(h);
                const int nw = std::max(1, int(std::lround(w * downscale)));
                const int nh = std::max(1, int(std::lround(h * downscale)));
                std::vector<uint8_t> scaled(size_t(nw) * size_t(nh) * 4u, 0);
                for (int y = 0; y < nh; ++y) {
                    const int y0 = int(y / downscale);
                    const int y1 = std::min(h, int((y + 1) / downscale));
                    for (int x = 0; x < nw; ++x) {
                        const int x0 = int(x / downscale);
                        const int x1 = std::min(w, int((x + 1) / downscale));
                        uint32_t acc[4] = {0, 0, 0, 0};
                        int count = 0;
                        for (int sy = y0; sy < std::max(y1, y0 + 1); ++sy) {
                            for (int sx = x0; sx < std::max(x1, x0 + 1); ++sx) {
                                const uint8_t* srcp = pixels + (size_t(sy) * size_t(w) + size_t(sx)) * 4u;
                                for (int c = 0; c < 4; ++c) acc[c] += srcp[c];
                                ++count;
                            }
                        }
                        uint8_t* dstp = scaled.data() + (size_t(y) * size_t(nw) + size_t(x)) * 4u;
                        for (int c = 0; c < 4; ++c) dstp[c] = uint8_t(acc[c] / uint32_t(count));
                    }
                }
                stbi_image_free(pixels);
                // Feed the premultiply loop below from the scaled buffer by
                // swapping it into `pixels` via a small shim: reuse `scaled`
                // as the source and set dims; freed at return path below.
                // (Implemented by copying into out directly here.)
                out.width = nw;
                out.height = nh;
                out.channels = 4;
                out.color = true;
                out.bearing_x = int(std::lround(bearing_x * downscale));
                out.bearing_y = int(std::lround(bearing_y * downscale));
                out.scale_factor = 1.0f;
                out.pixels.resize(scaled.size());
                for (size_t i = 0; i + 3 < scaled.size(); i += 4) {
                    const uint8_t alpha = scaled[i + 3];
                    out.pixels[i + 0] = uint8_t(scaled[i + 0] * alpha / 255);
                    out.pixels[i + 1] = uint8_t(scaled[i + 1] * alpha / 255);
                    out.pixels[i + 2] = uint8_t(scaled[i + 2] * alpha / 255);
                    out.pixels[i + 3] = alpha;
                }
                return true;
            }
            out.width = w;
            out.height = h;
            out.channels = 4;
            out.color = true;
            out.bearing_x = int(std::lround(bearing_x));
            out.bearing_y = int(std::lround(bearing_y));
            out.pixels.resize(size_t(w) * size_t(h) * 4u);
            for (size_t i = 0; i < size_t(w) * size_t(h); ++i) {
                const uint8_t alpha = pixels[i * 4 + 3];
                out.pixels[i * 4 + 0] = uint8_t(pixels[i * 4 + 0] * alpha / 255);
                out.pixels[i * 4 + 1] = uint8_t(pixels[i * 4 + 1] * alpha / 255);
                out.pixels[i * 4 + 2] = uint8_t(pixels[i * 4 + 2] * alpha / 255);
                out.pixels[i * 4 + 3] = alpha;
            }
            stbi_image_free(pixels);
            return true;
        }
    }
    return false;
}


struct FaceEntry {
    FT_Face ft = nullptr;
    uint32_t upem = 1000;
    hb_font_t* hb = nullptr;
    std::string family;
    int weight = 400;
    bool italic = false;
    bool color_capable = false;
    std::string source_path;
    std::string file_bytes; // whole font file, only for CBDT faces
    FT_Long lazy_index = -1; // >=0: face not opened yet (path in source_path)
    // Variable-font wght axis (OpenType variations). Static faces leave
    // has_wght false and use family blending / synthetic interpolation.
    // Fingerprint of the face's glyph order/cmap. Faces that share a family
    // name can come from different files/versions with different glyph IDs;
    // weight interpolation may only mix faces with the same signature.
    uint64_t glyph_sig = 0;
    bool has_wght = false;
    uint32_t wght_axis = 0;
    float wght_min = 100.0f;
    float wght_default = 400.0f;
    float wght_max = 900.0f;
    std::vector<FT_Fixed> var_coords; // design coords (16.16) for every axis
    float var_ft_weight = -1.0f;      // last weight applied to the FT face
    float var_hb_weight = -1.0f;      // last weight applied to the hb font
};

struct FontDb {
    FT_Library library = nullptr;
    std::vector<FaceEntry> faces;
    FontId default_id = kInvalidFont;
    FontId embedded_id = kInvalidFont;
    FontId mono_id = kInvalidFont;
    bool mono_loaded = false;
    // System faces for scripts the embedded font does not cover.
    std::vector<FontId> fallbacks;
    // Family registry: lowercased family -> (weight, italic) -> face.
    std::map<std::pair<std::string, std::pair<int, bool>>, FontId> families;
    std::set<std::string> loaded_paths;
    std::string default_family;
    FontId emoji_id = kInvalidFont;
    uint64_t generation_counter = 0;

    bool ensure_library() {
        if (library) return true;
        if (FT_Init_FreeType(&library) != 0) {
            BAMBOO_ERROR("FreeType: cannot initialize library");
            library = nullptr;
            return false;
        }
        // Use grayscale coverage rendering (no subpixel colour fringing) so
        // glyphs look solid on every background, like the default on Linux.
        FT_Library_SetLcdFilter(library, FT_LCD_FILTER_NONE);
        return true;
    }

    static std::string lower_ascii(std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) out += char(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    static int weight_from_style(std::string_view style_name, bool bold_flag) {
        const std::string s = lower_ascii(style_name);
        auto has = [&](std::string_view needle) { return s.find(needle) != std::string::npos; };
        if (has("black") || has("heavy")) return 900;
        if (has("extrabold") || has("ultrabold")) return 800;
        if (has("semibold") || has("demibold")) return 600;
        if (has("bold")) return 700;
        if (has("medium")) return 500;
        if (has("light") && !has("highlight")) return (has("extralight") || has("ultralight")) ? 200 : 300;
        if (has("thin") || has("hairline")) return 100;
        return bold_flag ? 700 : 400;
    }

    static std::string decode_utf16be_name(const FT_Byte* bytes, FT_UInt len) {
        std::string out;
        out.reserve(len / 2);
        for (FT_UInt i = 0; i + 1 < len; i += 2) {
            uint32_t cp = (uint32_t(bytes[i]) << 8) | uint32_t(bytes[i + 1]);
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 3 < len) {
                const uint32_t lo = (uint32_t(bytes[i + 2]) << 8) | uint32_t(bytes[i + 3]);
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    i += 2;
                }
            }
            if (cp < 0x80) {
                out.push_back(char(cp));
            } else if (cp < 0x800) {
                out.push_back(char(0xC0 | (cp >> 6)));
                out.push_back(char(0x80 | (cp & 0x3F)));
            } else if (cp < 0x10000) {
                out.push_back(char(0xE0 | (cp >> 12)));
                out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(char(0x80 | (cp & 0x3F)));
            } else {
                out.push_back(char(0xF0 | (cp >> 18)));
                out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(char(0x80 | (cp & 0x3F)));
            }
        }
        return out;
    }

    static std::string read_sfnt_name(FT_Face face, FT_UShort name_id) {
        const FT_UInt count = FT_Get_Sfnt_Name_Count(face);
        std::string fallback;
        for (FT_UInt i = 0; i < count; ++i) {
            FT_SfntName name{};
            if (FT_Get_Sfnt_Name(face, i, &name) != 0 || name.name_id != name_id) continue;
            std::string value;
            if (name.platform_id == TT_PLATFORM_MICROSOFT ||
                name.platform_id == TT_PLATFORM_APPLE_UNICODE) {
                value = decode_utf16be_name(name.string, name.string_len);
            } else if (name.platform_id == TT_PLATFORM_MACINTOSH) {
                value.assign(reinterpret_cast<const char*>(name.string), name.string_len);
            }
            if (value.empty()) continue;
            if (name.platform_id == TT_PLATFORM_MICROSOFT && name.language_id == 0x0409) {
                return value;
            }
            if (fallback.empty()) fallback = std::move(value);
        }
        return fallback;
    }

    void detect_wght_axis(FaceEntry& entry, FT_Face face) {
        entry.has_wght = false;
        entry.var_coords.clear();
        if (!FT_HAS_MULTIPLE_MASTERS(face)) return;
        FT_MM_Var* mm = nullptr;
        if (FT_Get_MM_Var(face, &mm) != 0 || !mm) return;
        entry.var_coords.resize(mm->num_axis);
        for (FT_UInt i = 0; i < mm->num_axis; ++i) {
            entry.var_coords[i] = mm->axis[i].def;
            if (mm->axis[i].tag == FT_MAKE_TAG('w', 'g', 'h', 't')) {
                entry.has_wght = true;
                entry.wght_axis = i;
                entry.wght_min = float(mm->axis[i].minimum) / 65536.0f;
                entry.wght_default = float(mm->axis[i].def) / 65536.0f;
                entry.wght_max = float(mm->axis[i].maximum) / 65536.0f;
                entry.weight = int(std::lround(entry.wght_default));
            }
        }
        if (library) FT_Done_MM_Var(library, mm);
        else FT_Done_MM_Var(face->glyph->library, mm);
    }

    static bool probe_color_capable(FT_Face face) {
        const FT_UInt glyph_index = FT_Get_Char_Index(face, 0x1F600);
        if (glyph_index == 0) return false;
        // Bitmap strikes (CBDT) are selected, not sized: FT_Set_Char_Size
        // fails outright on strike-only fonts like Noto Color Emoji.
        for (int i = 0; i < face->num_fixed_sizes; ++i) {
            const int select_err = FT_Select_Size(face, i);
            const int load_err = select_err == 0 ? FT_Load_Glyph(face, glyph_index, FT_LOAD_COLOR | FT_LOAD_NO_HINTING) : -1;
            if (select_err != 0 || load_err != 0) continue;
            const int render_err = FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL);
            if (face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) return true;
        }
        for (int size : {128, 64, 32}) {
            if (FT_Set_Char_Size(face, 0, FT_F26Dot6(size * 64), 72, 72) != 0) continue;
            if (FT_Load_Glyph(face, glyph_index, FT_LOAD_COLOR | FT_LOAD_NO_HINTING) != 0) {
                continue;
            }
            FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL);
            if (face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) return true;
        }
        return false;
    }

    static uint64_t glyph_signature(FT_Face face) {
        uint64_t h = 1469598103934665603ull;
        auto mix = [&h](uint64_t v) {
            h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
        };
        mix(uint64_t(face->units_per_EM));
        mix(uint64_t(face->num_glyphs));
        for (FT_ULong cp = 32; cp <= 126; ++cp) mix(uint64_t(FT_Get_Char_Index(face, cp)));
        for (FT_ULong cp = 160; cp <= 255; ++cp) mix(uint64_t(FT_Get_Char_Index(face, cp)));
        return h;
    }

    void fill_metadata(FaceEntry& entry, FT_Face face) {
        // Prefer the typographic family (name ID 16) and OS/2 weight class:
        // Google Fonts static files (e.g. Inter Medium) carry "Inter Medium"
        // as legacy family ID 1 but typographic family "Inter", and weight
        // 500/600 in OS/2 with a "Regular" style name.
        const std::string legacy_family = face->family_name ? face->family_name : "";
        const std::string typo_family = read_sfnt_name(face, TT_NAME_ID_TYPOGRAPHIC_FAMILY);
        entry.family = !typo_family.empty() ? typo_family : legacy_family;
        const std::string style_name = face->style_name ? face->style_name : "";
        const std::string typo_sub = read_sfnt_name(face, TT_NAME_ID_TYPOGRAPHIC_SUBFAMILY);
        const std::string style_text = style_name + " " + typo_sub;
        const std::string style_lower = lower_ascii(style_text);
        const bool bold = (face->style_flags & FT_STYLE_FLAG_BOLD) != 0;
        int os2_weight = 0;
        if (const TT_OS2* os2 = static_cast<const TT_OS2*>(
                FT_Get_Sfnt_Table(face, ft_sfnt_os2))) {
            if (os2->version != 0xFFFF && os2->usWeightClass > 0) {
                os2_weight = std::clamp<int>(os2->usWeightClass, 1, 1000);
            }
        }
        entry.weight = os2_weight > 0 ? os2_weight : weight_from_style(style_text, bold);
        entry.italic = (face->style_flags & FT_STYLE_FLAG_ITALIC) != 0 ||
                       style_lower.find("italic") != std::string::npos ||
                       style_lower.find("oblique") != std::string::npos;
        detect_wght_axis(entry, face);
        entry.glyph_sig = glyph_signature(face);
        entry.color_capable = probe_color_capable(face);
    }

    FontId register_entry(FaceEntry&& entry) {
        const bool color = entry.color_capable;
        const std::string family = entry.family;
        const int weight = entry.weight;
        const bool italic = entry.italic;
        faces.push_back(std::move(entry));
        ++generation_counter;
        const FontId id = FontId(faces.size() - 1);
        if (!family.empty()) {
            families.emplace(std::make_pair(lower_ascii(family),
                                            std::make_pair(weight, italic)),
                             id);
        }
        if (color && emoji_id == kInvalidFont) emoji_id = id;
        return id;
    }

    static void attach_face(FaceEntry& entry, FT_Face face) {
        // Shape in font units (upem) so advances are independent of the
        // FreeType pixel size; rasterization sets the pixel size separately.
        const uint32_t upem = face->units_per_EM != 0 ? uint32_t(face->units_per_EM) : 1000u;
        hb_face_t* hb_face = hb_ft_face_create_referenced(face);
        hb_font_t* hb = hb_font_create(hb_face);
        hb_ot_font_set_funcs(hb);
        hb_font_set_scale(hb, int(upem), int(upem));
        hb_face_destroy(hb_face);
        entry.ft = face;
        entry.upem = upem;
        entry.hb = hb;
        entry.var_ft_weight = -1.0f;
        entry.var_hb_weight = -1.0f;
    }

    FontId adopt(FT_Face face) {
        FaceEntry entry;
        attach_face(entry, face);
        fill_metadata(entry, face);
        return register_entry(std::move(entry));
    }

    // Registers a face from a file without keeping it open: the FT_Face is
    // used only to read metadata and then destroyed, so system-font scans do
    // not keep every face file mapped for the process lifetime. The real
    // face opens on first use (see ensure_loaded).
    FontId register_lazy(const std::string& path, FT_Long index, FT_Face temp) {
        FaceEntry entry;
        entry.lazy_index = index;
        entry.source_path = path;
        fill_metadata(entry, temp);
        return register_entry(std::move(entry));
    }

    bool ensure_loaded(FaceEntry& entry) {
        if (entry.ft) return true;
        if (entry.lazy_index < 0 || !ensure_library()) return false;
        FT_Face face = nullptr;
        if (FT_New_Face(library, entry.source_path.c_str(), entry.lazy_index, &face) != 0) {
            entry.lazy_index = -2;
            return false;
        }
        attach_face(entry, face);
        entry.lazy_index = -1;
        ensure_cbdt(entry);
        return true;
    }

    // CBDT (color PNG strikes) cannot be loaded by the vendored FreeType, so
    // those faces keep the whole file and are rasterized by decode_cbdt_glyph.
    // This must run even when the face was registered earlier (system font
    // scan / lazy load): otherwise color emoji are treated as plain outlines
    // and come out blank.
    void ensure_cbdt(FaceEntry& entry) {
        if (!entry.file_bytes.empty() || entry.source_path.empty()) return;
        std::ifstream in(entry.source_path, std::ios::binary);
        if (!in) return;
        std::string bytes((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
        uint32_t cbdt_at = 0;
        if (!sfnt_table_offset(bytes, "CBDT", cbdt_at)) return;
        entry.file_bytes = std::move(bytes);
        entry.color_capable = true;
        if (emoji_id == kInvalidFont) {
            emoji_id = FontId(&entry - faces.data());
        }
    }

    FontId load(const std::string& path) {
        if (!loaded_paths.insert(path).second) {
            // Already loaded: return its first registered face. Make sure a
            // color face registered by another path still gets its CBDT data.
            for (size_t i = 0; i < faces.size(); ++i) {
                if (faces[i].source_path == path) {
                    ensure_cbdt(faces[i]);
                    return FontId(i);
                }
            }
            return kInvalidFont;
        }
        if (!ensure_library()) return kInvalidFont;
        FontId first = kInvalidFont;
        for (FT_Long index = 0;; ++index) {
            FT_Face face = nullptr;
            if (FT_New_Face(library, path.c_str(), index, &face) != 0) break;
            const FontId id = adopt(face);
            if (id != kInvalidFont) faces[id].source_path = path;
            if (first == kInvalidFont) first = id;
        }
        if (first == kInvalidFont) {
            BAMBOO_WARN("FreeType: cannot open font '%s'", path.c_str());
            loaded_paths.erase(path);
        } else {
            ensure_cbdt(faces[first]);
        }
        return first;
    }

    FontId load_lazy(const std::string& path) {
        if (!loaded_paths.insert(path).second) {
            for (size_t i = 0; i < faces.size(); ++i) {
                if (faces[i].source_path == path) {
                    ensure_cbdt(faces[i]);
                    return FontId(i);
                }
            }
            return kInvalidFont;
        }
        if (!ensure_library()) return kInvalidFont;
        FontId first = kInvalidFont;
        for (FT_Long index = 0;; ++index) {
            FT_Face temp = nullptr;
            if (FT_New_Face(library, path.c_str(), index, &temp) != 0) break;
            const FontId id = register_lazy(path, index, temp);
            FT_Done_Face(temp);
            if (first == kInvalidFont) first = id;
        }
        if (first == kInvalidFont) loaded_paths.erase(path);
        return first;
    }

    FontId load_memory(const unsigned char* start, const unsigned char* end) {
        if (!ensure_library()) return kInvalidFont;
        const auto size = FT_Long(end - start);
        FT_Face face = nullptr;
        if (FT_New_Memory_Face(library, start, size, 0, &face) != 0) {
            return kInvalidFont;
        }
        return adopt(face);
    }

    FontId load_embedded() {
#if defined(BAMBOO_EMBEDDED_RESOURCES)
        const detail::EmbeddedBlob blob = detail::embedded_blob(detail::kEmbeddedBlobFont);
        const FontId id = (blob.data && blob.size)
                              ? load_memory(blob.data, blob.data + blob.size)
                              : kInvalidFont;
#else
        const FontId id = load_memory(bamboo_font_start, bamboo_font_end);
#endif
        if (embedded_id == kInvalidFont) embedded_id = id;
        return id;
    }

    // Embedded mono chain (editor default): Obel Mono first - the Innerta /
    // scrakk-web editor mono - then Lilex as the coverage fallback.
    FontId load_embedded_mono() {
        if (mono_loaded) return mono_id;
        mono_loaded = true;
#if defined(BAMBOO_EMBEDDED_RESOURCES)
        const auto load_blob = [this](int id) {
            const detail::EmbeddedBlob blob = detail::embedded_blob(id);
            if (blob.data && blob.size) load_memory(blob.data, blob.data + blob.size);
        };
        const detail::EmbeddedBlob mono_blob = detail::embedded_blob(detail::kEmbeddedBlobMono);
        mono_id = (mono_blob.data && mono_blob.size)
                      ? load_memory(mono_blob.data, mono_blob.data + mono_blob.size)
                      : kInvalidFont;
        load_blob(detail::kEmbeddedBlobLilex);
        load_blob(detail::kEmbeddedBlobLilexBold);
        load_blob(detail::kEmbeddedBlobLilexItalic);
        load_blob(detail::kEmbeddedBlobLilexBoldItalic);
#else
        mono_id = load_memory(bamboo_mono_start, bamboo_mono_end);
        load_memory(bamboo_lilex_start, bamboo_lilex_end);
        load_memory(bamboo_lilex_bold_start, bamboo_lilex_bold_end);
        load_memory(bamboo_lilex_italic_start, bamboo_lilex_italic_end);
        load_memory(bamboo_lilex_bold_italic_start, bamboo_lilex_bold_italic_end);
#endif
        return mono_id;
    }

    FaceEntry* get(FontId id) {
        if (id == kInvalidFont || id >= faces.size()) return nullptr;
        FaceEntry& entry = faces[id];
        if (!entry.ft && entry.lazy_index >= 0 && !ensure_loaded(entry)) return nullptr;
        return entry.ft ? &entry : nullptr;
    }
};

FontDb& db() {
    static FontDb database;
    return database;
}

std::string executable_dir() {
#if defined(_WIN32)
    char buf[MAX_PATH];
    const DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (len == 0) return ".";
    return std::filesystem::path(std::string(buf, len)).parent_path().string();
#else
    std::error_code ec;
    auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) return ".";
    return exe.parent_path().string();
#endif
}

bool file_exists(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

std::string find_default_font() {
    const std::string dir = executable_dir();
    const std::vector<std::string> candidates = {
        dir + "/assets/fonts/Inter-Regular.ttf",
        dir + "/../assets/fonts/Inter-Regular.ttf",
        "assets/fonts/Inter-Regular.ttf",
        "../assets/fonts/Inter-Regular.ttf",
        "/usr/share/fonts/truetype/inter-zorin-os/Inter-Regular.ttf",
        "/usr/share/fonts/truetype/inter/Inter-Regular.ttf",
        "/usr/share/fonts/opentype/inter/Inter-Regular.otf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    for (const auto& path : candidates) {
        if (file_exists(path)) return path;
    }
    return {};
}

void set_face_size(FaceEntry& entry, float px) {
    if (!entry.ft) return;
    if (px <= 0.0f) px = 15.0f;
    FT_Set_Char_Size(entry.ft, 0, FT_F26Dot6(px * 64.0f + 0.5f), 72, 72);
}

void set_size(FontId id, float px) {
    FaceEntry* entry = db().get(id);
    if (!entry) return;
    set_face_size(*entry, px);
}

void apply_ft_weight(FaceEntry& entry, float weight) {
    if (!entry.has_wght || !entry.ft) return;
    const float w = std::clamp(weight, entry.wght_min, entry.wght_max);
    if (entry.var_ft_weight == w) return;
    if (entry.var_coords.empty() || entry.wght_axis >= entry.var_coords.size()) return;
    entry.var_coords[entry.wght_axis] = static_cast<FT_Fixed>(w * 65536.0 + 0.5);
    if (FT_Set_Var_Design_Coordinates(entry.ft, FT_UInt(entry.var_coords.size()),
                                      entry.var_coords.data()) == 0) {
        entry.var_ft_weight = w;
    }
}

void apply_hb_weight(FaceEntry& entry, float weight) {
    if (!entry.has_wght || !entry.hb) return;
    const float w = std::clamp(weight, entry.wght_min, entry.wght_max);
    if (entry.var_hb_weight == w) return;
    if (entry.var_coords.empty() || entry.wght_axis >= entry.var_coords.size()) return;
    std::vector<float> coords(entry.var_coords.size());
    for (size_t i = 0; i < entry.var_coords.size(); ++i) {
        coords[i] = float(double(entry.var_coords[i]) / 65536.0);
    }
    coords[entry.wght_axis] = w;
    hb_font_set_var_coords_design(entry.hb, coords.data(), unsigned(coords.size()));
    entry.var_hb_weight = w;
}

// Bounded shaped-run cache (the GPUI `LineLayoutCache` idea, C++ edition).
// Every dirty frame re-lays-out the whole tree, so shaping the same words over
// and over is both the CPU and the allocator hot spot. Keys are (font, px,
// text hash) and the stored text verifies the hash. A FIFO byte budget keeps
// the heap flat instead of growing with every distinct string ever shown.
struct ShapeKey {
    FontId font = kInvalidFont;
    uint32_t px = 0; // bit pattern of the float size
    uint64_t hash = 0;
    // Cell-mode shaping: ligatures/contextual alternates off, so one glyph per
    // cluster and a fixed column map. A separate cache entry per text.
    bool cell_mode = false;
    // Non-zero only for variable faces: advances depend on the wght axis.
    uint16_t weight_q = 0;

    bool operator==(const ShapeKey& other) const {
        return font == other.font && px == other.px && hash == other.hash &&
               cell_mode == other.cell_mode && weight_q == other.weight_q;
    }
};

struct ShapeKeyHash {
    size_t operator()(const ShapeKey& k) const {
        uint64_t h = uint64_t(k.font) * 0x9E3779B97F4A7C15ull;
        h ^= uint64_t(k.px) * 0xC2B2AE3D27D4EB4Full;
        h ^= k.hash;
        h ^= k.cell_mode ? 0x9E3779B97F4A7C15ull : 0ull;
        h ^= uint64_t(k.weight_q) * 0x165667B19E3779F9ull;
        return size_t(h ^ (h >> 32));
    }
};

struct ShapeEntry {
    ShapedRun run{};
    std::string text{};
};

struct ShapeCache {
    static constexpr size_t kBudget = 4u * 1024 * 1024; // shaped-run byte budget

    std::unordered_map<ShapeKey, ShapeEntry, ShapeKeyHash> map{};
    std::deque<ShapeKey> order{};
    size_t bytes = 0;

    static uint64_t fnv1a(std::string_view text) {
        uint64_t h = 0xCBF29CE484222325ull;
        for (const char c : text) {
            h ^= uint8_t(c);
            h *= 0x100000001B3ull;
        }
        return h;
    }

    static size_t entry_bytes(const ShapeEntry& e) {
        return e.text.capacity() + e.run.glyphs.capacity() * sizeof(ShapedGlyph) +
               sizeof(ShapeEntry);
    }

    void insert(const ShapeKey& key, std::string_view text, const ShapedRun& run) {
        ShapeEntry entry;
        entry.text.assign(text);
        entry.run = run;
        bytes += entry_bytes(entry);
        order.push_back(key);
        map.emplace(key, std::move(entry));

        // FIFO eviction until back under budget. Stale queue entries (keys
        // already evicted) are skipped.
        while (bytes > kBudget && !order.empty()) {
            const ShapeKey oldest = order.front();
            order.pop_front();
            const auto it = map.find(oldest);
            if (it == map.end()) continue;
            bytes -= entry_bytes(it->second);
            map.erase(it);
        }
    }
};

ShapeCache& shape_cache() {
    // Main-thread only today; a mutex would go here if shaping moves threads.
    static ShapeCache cache;
    return cache;
}

bool shape_cache_lookup(FontId id, float px, std::string_view utf8, bool cell_mode,
                        uint16_t weight_q, ShapedRun& out) {
    const ShapeKey key{id, std::bit_cast<uint32_t>(px), ShapeCache::fnv1a(utf8), cell_mode,
                       weight_q};
    const auto hit = shape_cache().map.find(key);
    if (hit != shape_cache().map.end() && hit->second.text == utf8) {
        out = hit->second.run;
        return true;
    }
    return false;
}

void shape_cache_insert(FontId id, float px, std::string_view utf8, bool cell_mode,
                        uint16_t weight_q, const ShapedRun& run) {
    shape_cache().insert(
        ShapeKey{id, std::bit_cast<uint32_t>(px), ShapeCache::fnv1a(utf8), cell_mode,
                 weight_q},
        utf8, run);
}

} // namespace

bool init() {
    if (db().default_id != kInvalidFont) return true;
    // The embedded font always wins: it is the one used to bake the atlas, so
    // metrics and glyph coverage match on every machine.
    db().default_id = db().load_embedded();
    if (db().default_id == kInvalidFont) {
        const std::string path = find_default_font();
        if (path.empty()) {
            BAMBOO_ERROR("No default font found (looked for Inter/DejaVu)");
            return false;
        }
        db().default_id = db().load(path);
    }
    if (db().default_id == kInvalidFont) return false;
    // The embedded mono chain ships with the engine so the code editor's
    // default ("monospace") resolves to Obel Mono on any machine.
    db().load_embedded_mono();
    return true;
}

FontId default_font() {
    if (db().default_id == kInvalidFont) init();
    return db().default_id;
}

FontId embedded_font() {
    if (db().embedded_id == kInvalidFont) db().load_embedded();
    return db().embedded_id;
}

FontId load_font(std::string_view path) {
    return db().load(std::string(path));
}

FontId fallback_font(uint32_t codepoint) {
    if (db().default_id == kInvalidFont) init();
    FontDb& database = db();
    if (database.fallbacks.empty()) {
        // Faces Inter does not ship: Hebrew/Arabic, CJK and color emoji. They
        // load lazily on the first codepoint the primary face cannot draw.
        for (const char* path :
             {"/usr/share/fonts/truetype/noto/NotoSansHebrew-Regular.ttf",
              "/usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf",
              "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
              "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
              "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf"}) {
            const FontId fallback = database.load(path);
            if (fallback != kInvalidFont) database.fallbacks.push_back(fallback);
        }
    }
    // Emoji ranges prefer a color-capable face (probed at registration);
    // otherwise a CJK face would win a monochrome triangle over the emoji.
    const bool emoji_range = codepoint >= 0x1F000 ||
                             (codepoint >= 0x2600 && codepoint <= 0x2BFF);
    if (emoji_range && database.emoji_id != kInvalidFont) {
        FaceEntry* face = database.get(database.emoji_id);
        if (face && FT_Get_Char_Index(face->ft, codepoint) != 0) return database.emoji_id;
    }
    for (const FontId fallback : database.fallbacks) {
        FaceEntry* face = database.get(fallback);
        if (face && FT_Get_Char_Index(face->ft, codepoint) != 0) return fallback;
    }
    // Generic: any registered face that covers the codepoint.
    for (size_t i = 0; i < database.faces.size(); ++i) {
        FaceEntry* face = database.get(FontId(i));
        if (face && FT_Get_Char_Index(face->ft, codepoint) != 0) return FontId(i);
    }
    return kInvalidFont;
}

FontId font_for_family(std::string_view family, int weight, bool italic) {
    FontDb& database = db();
    if (database.families.empty()) return kInvalidFont;
    std::string key = FontDb::lower_ascii(family);
    if (key == "monospace") {
        // Generic monospace: the embedded chain first (Obel Mono, then
        // Lilex), then preferred families, then any registered family whose
        // name mentions mono (deterministic map order).
        database.load_embedded_mono();
        static const char* preferred[] = {
            "obel mono", "lilex",
            "jetbrains mono", "fira code", "cascadia code", "source code pro",
            "roboto mono", "ubuntu mono", "dejavu sans mono", "liberation mono",
            "noto sans mono", "hack", "menlo", "consolas"};
        for (const char* candidate : preferred) {
            if (const FontId found = font_for_family(candidate, weight, italic);
                found != kInvalidFont) {
                return found;
            }
        }
        for (const auto& [entry_key, id] : database.families) {
            if (entry_key.first.find("mono") != std::string::npos) {
                (void)id;
                return font_for_family(entry_key.first, weight, italic);
            }
        }
        return kInvalidFont;
    }
    FontId best = kInvalidFont;
    int best_score = 0x7FFFFFFF;
    // The registry is an ordered map keyed by (family, weight, italic):
    // walk only this family's entries. Scanning the whole map made every
    // text measurement O(all registered faces) - thousands after a system
    // font scan - which dominated frame time once the layout cache hit.
    for (auto it = database.families.lower_bound({key, {0, false}});
         it != database.families.end() && it->first.first == key; ++it) {
        const auto& [entry_key, id] = *it;
        const int score = std::abs(entry_key.second.first - weight) +
                          (entry_key.second.second != italic ? 1000 : 0);
        if (score < best_score) {
            best_score = score;
            best = id;
        }
    }
    return best;
}

bool load_font_file(std::string_view path) {
    return db().load(std::string(path)) != kInvalidFont;
}

uint64_t font_generation() { return db().generation_counter; }

FontId font_for_family_or_default(std::string_view family, int weight, bool italic) {
    if (!family.empty()) return font_for_family(family, weight, italic);
    if (!db().default_family.empty()) {
        return font_for_family(db().default_family, weight, italic);
    }
    return kInvalidFont;
}

namespace {

std::vector<std::string> collect_system_font_paths() {
    std::vector<std::string> out;
    std::vector<std::string> roots;
#if defined(_WIN32)
    if (const char* windir = std::getenv("WINDIR")) {
        roots.push_back(std::string(windir) + "/Fonts");
    }
    if (const char* local = std::getenv("LOCALAPPDATA")) {
        roots.push_back(std::string(local) + "/Microsoft/Windows/Fonts");
    }
#endif
    if (const char* home = std::getenv("HOME")) {
        roots.push_back(std::string(home) + "/.local/share/fonts");
        roots.push_back(std::string(home) + "/.fonts");
    }
    roots.push_back("/usr/share/fonts");
    roots.push_back("/usr/local/share/fonts");
    std::error_code ec;
    for (const std::string& root : roots) {
        if (!std::filesystem::is_directory(root, ec)) continue;
        for (auto& entry : std::filesystem::recursive_directory_iterator(root, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string path = entry.path().string();
            std::string ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return char(std::tolower(c)); });
            if (ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".woff" ||
                ext == ".woff2") {
                out.push_back(std::move(path));
            }
        }
    }
    return out;
}

std::vector<std::string> g_system_font_queue;
std::size_t g_system_font_cursor = 0;
bool g_system_font_enumerated = false;

void ensure_system_font_queue() {
    if (g_system_font_enumerated) return;
    g_system_font_queue = collect_system_font_paths();
    g_system_font_cursor = 0;
    g_system_font_enumerated = true;
}

} // namespace

void scan_system_fonts() {
    ensure_system_font_queue();
    while (g_system_font_cursor < g_system_font_queue.size()) {
        db().load_lazy(g_system_font_queue[g_system_font_cursor++]);
    }
    g_system_font_queue.clear();
    g_system_font_cursor = 0;
    g_system_font_enumerated = false;
}

bool scan_system_fonts_step(std::size_t max_files) {
    ensure_system_font_queue();
    std::size_t done = 0;
    while (g_system_font_cursor < g_system_font_queue.size() && done < max_files) {
        db().load_lazy(g_system_font_queue[g_system_font_cursor++]);
        ++done;
    }
    if (g_system_font_cursor >= g_system_font_queue.size()) {
        g_system_font_queue.clear();
        g_system_font_cursor = 0;
        g_system_font_enumerated = false;
        return false;
    }
    return true;
}

bool set_default_family(std::string_view family) {
    db().default_family = FontDb::lower_ascii(family);
    return db().default_family.empty() ||
           font_for_family(family, 400, false) != kInvalidFont;
}

FontId default_family_font(int weight, bool italic) {
    if (!db().default_family.empty()) {
        if (const FontId id = font_for_family(db().default_family, weight, italic);
            id != kInvalidFont) {
            return id;
        }
    }
    return default_font();
}

bool set_default_font(std::string_view path) {
    FontId id = db().load(std::string(path));
    if (id == kInvalidFont) return false;
    db().default_id = id;
    return true;
}

FontMetrics font_metrics(FontId id, float px) {
    FontMetrics m;
    FaceEntry* entry = db().get(id);
    if (!entry) return m;
    set_size(id, px);
    m.ascent = float(entry->ft->size->metrics.ascender) / 64.0f;
    m.descent = -float(entry->ft->size->metrics.descender) / 64.0f;
    m.line_height = float(entry->ft->size->metrics.height) / 64.0f;
    if (m.line_height <= 0.0f) m.line_height = px * 1.2f;
    return m;
}

ShapedRun shape_impl(FontId id, float px, std::string_view utf8, bool cell_mode,
                       float weight) {
    ShapedRun out;
    FaceEntry* entry = db().get(id);
    if (!entry || utf8.empty()) return out;

    const float target_weight =
        weight > 0.0f ? weight : (entry->has_wght ? entry->wght_default : float(entry->weight));
    const uint16_t weight_q = entry->has_wght ? weight_quantized(target_weight) : 0;

    // Cache hit: skip FreeType/HarfBuzz work entirely.
    ShapedRun cached;
    if (shape_cache_lookup(id, px, utf8, cell_mode, weight_q, cached)) return cached;

    if (entry->has_wght) apply_ft_weight(*entry, target_weight);
    set_face_size(*entry, px);

    // One reused buffer instead of create/destroy per call: HarfBuzz keeps its
    // internal allocations alive across resets, which keeps the heap flat.
    static hb_buffer_t* buffer = nullptr; // main-thread only (matches the cache)
    if (!buffer) buffer = hb_buffer_create();

    // Script fallback: the run is split where the face changes, so Hebrew or
    // Arabic text is shaped by the system Noto face while Latin stays in the
    // embedded one. Per-glyph font ids travel with the shaped result.
    const char* data = utf8.data();
    const int32_t length = int32_t(utf8.size());
    // Re-acquired per call: loading a fallback face can reallocate the face
    // vector, which would dangle a captured FaceEntry*.
    auto face_for = [&](UChar32 cp) -> FontId {
        FaceEntry* primary = db().get(id);
        if (primary && FT_Get_Char_Index(primary->ft, cp) != 0) return id;
        const FontId fallback = fallback_font(uint32_t(cp));
        return fallback != kInvalidFont ? fallback : id;
    };

    out.glyphs.reserve(utf8.size());
    float pen = 0.0f;
    int32_t index = 0;
    while (index < length) {
        const int32_t segment = index;
        UChar32 cp = 0;
        U8_NEXT(data, index, length, cp);
        const FontId face = face_for(cp);
        while (index < length) {
            int32_t probe = index;
            UChar32 next = 0;
            U8_NEXT(data, probe, length, next);
            // Variation selector / ZWJ glue an emoji sequence to its base:
            // they always stay in the current segment's face.
            if (next == 0xFE0F || next == 0x200D) {
                index = probe;
                continue;
            }
            if (face_for(next) != face) break;
            index = probe;
        }

        FaceEntry* face_entry = db().get(face);
        if (std::getenv("BAMBOO_FONT_DEBUG") && utf8.size() > 40) {
        }
        if (!face_entry) continue;
        if (face_entry->has_wght) {
            apply_hb_weight(*face_entry, weight_dequantized(weight_quantized(target_weight)));
        }
        hb_buffer_clear_contents(buffer);
        hb_buffer_add_utf8(buffer, data + segment, index - segment, 0, -1);
        hb_buffer_guess_segment_properties(buffer);
        hb_feature_t features[3];
        unsigned feature_count = 0;
        if (cell_mode) {
            // One glyph per cluster: a terminal grid cannot place an 'fi'
            // ligature across two columns.
            features[0] = {HB_TAG('l', 'i', 'g', 'a'), 0, 0, HB_FEATURE_GLOBAL_END};
            features[1] = {HB_TAG('c', 'l', 'i', 'g'), 0, 0, HB_FEATURE_GLOBAL_END};
            features[2] = {HB_TAG('c', 'a', 'l', 't'), 0, 0, HB_FEATURE_GLOBAL_END};
            feature_count = 3;
        }
        hb_shape(face_entry->hb, buffer, features, feature_count);

        unsigned count = 0;
        const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
        const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);
        const float units_to_px = px / float(face_entry->upem);
        for (unsigned i = 0; i < count; ++i) {
            ShapedGlyph g;
            g.glyph = infos[i].codepoint;
            g.x = pen;
            g.advance = float(positions[i].x_advance) * units_to_px;
            g.cluster = uint32_t(segment) + infos[i].cluster;
            g.font = face == id ? kInvalidFont : face;
            pen += g.advance;
            out.glyphs.push_back(g);
        }
    }
    out.width = pen;

    shape_cache_insert(id, px, utf8, cell_mode, weight_q, out);
    return out;
}

ShapedRun shape(FontId id, float px, std::string_view utf8, float weight) {
    return shape_impl(id, px, utf8, false, weight);
}

ShapedRun shape_cells(FontId id, float px, std::string_view utf8, float weight) {
    return shape_impl(id, px, utf8, true, weight);
}

namespace {

// Renders one face without weight adjustment. The caller has already set the
// face size (and variation coordinates when applicable) for outline faces.
// `synthetic_delta` is the CSS weight delta above the face's own weight;
// positive values expand the outline by a calibrated amount.
bool rasterize_face(FaceEntry& entry, uint32_t glyph, float px, GlyphBitmap& out,
                    float synthetic_delta, bool italic, float subpixel_x) {
    out = GlyphBitmap{};
    if (!entry.ft) return false;
    if (!entry.file_bytes.empty() && decode_cbdt_glyph(entry.file_bytes, glyph, px, out)) {
        out.scale_factor = px > 0.0f && out.height > 0 ? float(out.height) / px : 1.0f;
        out.advance = float(out.width) / out.scale_factor;
        return true;
    }

    // Color faces only expose fixed strike sizes: pick the requested size
    // when available, else the closest strike and report the ratio so the
    // atlas can scale the quad back to logical size.
    float strike_scale = 1.0f;
    if (entry.color_capable) {
        float applied = 0.0f;
        if (entry.ft->num_fixed_sizes > 0) {
            int best_index = -1;
            long best_diff = 0;
            for (int i = 0; i < entry.ft->num_fixed_sizes; ++i) {
                long h = entry.ft->available_sizes[i].y_ppem;
                if (h <= 0 || h > 2048) h = entry.ft->available_sizes[i].height;
                const long diff = std::labs(h - std::lround(px));
                if (best_index < 0 || diff < best_diff) {
                    best_index = i;
                    best_diff = diff;
                    applied = float(h);
                }
            }
            if (best_index >= 0) FT_Select_Size(entry.ft, best_index);
        }
        if (applied <= 0.0f) {
            applied = px;
            if (FT_Set_Char_Size(entry.ft, 0, FT_F26Dot6(px * 64.0f + 0.5f), 72, 72) != 0) {
                applied = 0;
                for (int size : {128, 96, 64, 48, 32, 16}) {
                    if (FT_Set_Char_Size(entry.ft, 0, FT_F26Dot6(size * 64), 72, 72) == 0) {
                        applied = float(size);
                        break;
                    }
                }
            }
        }
        if (applied > 0.0f && px > 0.0f) strike_scale = applied / px;
    }

    // Subpixel positioning: shift the outline by the fractional pen offset
    // before rasterizing, so a glyph drawn at x.25/x.5/x.75 is rendered for
    // that exact position instead of being a bitmap snapped to a whole pixel
    // and then smeared by the sampler. This is what Chromium and GPUI do
    // (GPUI: 4 horizontal subpixel variants, 1 vertical).
    FT_Vector delta{FT_Pos(std::lround(subpixel_x * 64.0f)), 0};
    FT_Matrix identity{0x10000, 0, 0, 0x10000};
    FT_Set_Transform(entry.ft, &identity, &delta);

    // No hinting: hinted stems snap to the pixel grid, which distorts shapes at
    // fractional sizes and fights subpixel placement. Chromium/GPUI rasterize
    // unhinted and let antialiasing + subpixel positioning carry the crispness.
    FT_Int32 load_flags =
        FT_LOAD_NO_HINTING | FT_LOAD_NO_AUTOHINT | FT_LOAD_TARGET_NORMAL | FT_LOAD_NO_BITMAP;
    if (entry.color_capable) load_flags = FT_LOAD_NO_HINTING | FT_LOAD_NO_AUTOHINT | FT_LOAD_COLOR;
    if (FT_Load_Glyph(entry.ft, glyph, load_flags) != 0) {
        FT_Set_Transform(entry.ft, nullptr, nullptr);
        return false;
    }
    // Color glyphs (CBDT/COLR): premultiplied BGRA straight from the strike.
    if (entry.color_capable) FT_Render_Glyph(entry.ft->glyph, FT_RENDER_MODE_NORMAL);
    if (entry.color_capable &&
        entry.ft->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) {
        FT_Set_Transform(entry.ft, nullptr, nullptr);
        const FT_Bitmap& bitmap = entry.ft->glyph->bitmap;
        out.channels = 4;
        out.color = true;
        out.width = int(bitmap.width);
        out.height = int(bitmap.rows);
        out.bearing_x = entry.ft->glyph->bitmap_left;
        out.bearing_y = entry.ft->glyph->bitmap_top;
        out.advance = float(entry.ft->glyph->advance.x) / 64.0f / strike_scale;
        out.scale_factor = strike_scale;
        if (out.width == 0 || out.height == 0) {
            out.pixels.clear();
            return true;
        }
        out.pixels.resize(size_t(out.width) * out.height * 4u);
        for (unsigned y = 0; y < bitmap.rows; ++y) {
            const uint8_t* src = bitmap.buffer + size_t(y) * bitmap.pitch;
            uint8_t* dst = out.pixels.data() + size_t(y) * out.width * 4u;
            for (int x = 0; x < out.width; ++x) {
                dst[x * 4 + 0] = src[x * 4 + 2]; // B->R swap (FT is BGRA)
                dst[x * 4 + 1] = src[x * 4 + 1];
                dst[x * 4 + 2] = src[x * 4 + 0];
                dst[x * 4 + 3] = src[x * 4 + 3];
            }
        }
        return true;
    }
    // Synthetic weight for single static faces (or faces beyond the family's
    // heaviest cut). Calibrated against Inter: the stem width grows ~0.0001875
    // em per CSS weight unit, matching Regular->Medium/SemiBold/Bold exactly.
    if (synthetic_delta > 0.0f && !entry.color_capable &&
        entry.ft->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
        const float ppem =
            entry.ft->size && entry.ft->size->metrics.x_ppem > 0
                ? float(entry.ft->size->metrics.x_ppem)
                : px;
        constexpr double kSyntheticEmPerWeight = 0.0001875;
        const FT_Pos strength = FT_Pos(std::llround(
            double(ppem) * 64.0 * kSyntheticEmPerWeight * double(synthetic_delta)));
        if (strength > 0 &&
            FT_Outline_EmboldenXY(&entry.ft->glyph->outline, strength, strength) == 0) {
            FT_GlyphSlot slot = entry.ft->glyph;
            if (slot->advance.x) slot->advance.x += strength;
            if (slot->advance.y) slot->advance.y += strength;
            slot->metrics.width += strength;
            slot->metrics.height += strength;
            slot->metrics.horiAdvance += strength;
            slot->metrics.vertAdvance += strength;
            slot->metrics.horiBearingY += strength;
        }
    }
    if (italic) {
        FT_GlyphSlot_Oblique(entry.ft->glyph);
    }
    if (FT_Render_Glyph(entry.ft->glyph, FT_RENDER_MODE_NORMAL) != 0) {
        FT_Set_Transform(entry.ft, nullptr, nullptr);
        return false;
    }
    FT_Set_Transform(entry.ft, nullptr, nullptr);

    const FT_Bitmap& bitmap = entry.ft->glyph->bitmap;
    out.channels = 1;
    out.width = int(bitmap.width);
    out.height = int(bitmap.rows);
    out.bearing_x = entry.ft->glyph->bitmap_left;
    out.bearing_y = entry.ft->glyph->bitmap_top;
    out.advance = float(entry.ft->glyph->advance.x) / 64.0f;

    if (out.width == 0 || out.height == 0) {
        out.pixels.clear();
        return true;
    }
    if (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY) {
        out.pixels.clear();
        return true;
    }

    // Grayscale coverage replicated across R/G/B (no subpixel colour fringing).
    out.channels = 1;
    out.pixels.resize(size_t(out.width) * out.height * 4u);
    for (unsigned y = 0; y < bitmap.rows; ++y) {
        const uint8_t* src = bitmap.buffer + size_t(y) * bitmap.pitch;
        uint8_t* dst = out.pixels.data() + size_t(y) * out.width * 4u;
        for (int x = 0; x < out.width; ++x) {
            const uint8_t c = src[x];
            dst[x * 4 + 0] = c;
            dst[x * 4 + 1] = c;
            dst[x * 4 + 2] = c;
            dst[x * 4 + 3] = 255;
        }
    }
    return true;
}

// Blends two grayscale coverage bitmaps aligned on the baseline. Used to
// interpolate continuous weights between adjacent static faces of a family
// (e.g. Inter 400+500 at 425 -> 25% Medium coverage). No variable font needed.
bool blend_gray_glyphs(const GlyphBitmap& a, const GlyphBitmap& b, float t, GlyphBitmap& out) {
    if (a.color || b.color) return false;
    out = GlyphBitmap{};
    out.channels = 1;
    out.advance = a.advance * (1.0f - t) + b.advance * t;
    const bool has_a = a.width > 0 && a.height > 0 && !a.pixels.empty();
    const bool has_b = b.width > 0 && b.height > 0 && !b.pixels.empty();
    if (!has_a && !has_b) return true;

    int left = 1000000, right = -1000000, top = -1000000, bottom = 1000000;
    auto include = [&](const GlyphBitmap& g) {
        left = std::min(left, g.bearing_x);
        right = std::max(right, g.bearing_x + g.width);
        top = std::max(top, g.bearing_y);
        bottom = std::min(bottom, g.bearing_y - g.height);
    };
    if (has_a) include(a);
    if (has_b) include(b);
    const int w = right - left;
    const int h = top - bottom;
    out.width = w;
    out.height = h;
    out.bearing_x = left;
    out.bearing_y = top;
    if (w <= 0 || h <= 0) return true;

    std::vector<float> coverage(size_t(w) * size_t(h), 0.0f);
    auto add = [&](const GlyphBitmap& g, float k, bool present) {
        if (!present || k <= 0.0f) return;
        const int ox = g.bearing_x - left;
        const int oy = top - g.bearing_y;
        for (int y = 0; y < g.height; ++y) {
            const uint8_t* src = g.pixels.data() + size_t(y) * size_t(g.width) * 4u;
            float* dst = coverage.data() + size_t(oy + y) * size_t(w) + size_t(ox);
            for (int x = 0; x < g.width; ++x) {
                dst[x] += float(src[size_t(x) * 4u]) * k;
            }
        }
    };
    add(a, 1.0f - t, has_a);
    add(b, t, has_b);

    out.pixels.resize(size_t(w) * size_t(h) * 4u);
    for (size_t i = 0; i < coverage.size(); ++i) {
        const float v = std::clamp(coverage[i], 0.0f, 255.0f);
        const uint8_t c = uint8_t(v + 0.5f);
        out.pixels[i * 4u + 0] = c;
        out.pixels[i * 4u + 1] = c;
        out.pixels[i * 4u + 2] = c;
        out.pixels[i * 4u + 3] = 255;
    }
    return true;
}

struct WeightPlan {
    FontId low = kInvalidFont;
    FontId high = kInvalidFont;
    float mix = 0.0f;
    float target = 400.0f;
    bool variable = false;
};

WeightPlan plan_weight(FontId id, const FaceEntry& base, float requested) {
    WeightPlan plan;
    plan.low = id;
    plan.target = std::clamp(requested > 0.0f ? requested : float(base.weight), 1.0f, 1000.0f);
    if (base.has_wght) {
        plan.variable = true;
        return plan;
    }
    if (base.color_capable || base.family.empty()) return plan;

    FontDb& d = db();
    const std::string family = FontDb::lower_ascii(base.family);
    FontId lower = kInvalidFont;
    FontId upper = kInvalidFont;
    float lower_w = -1.0f;
    float upper_w = 1e9f;
    const uint64_t base_sig = base.glyph_sig;
    auto consider = [&](FontId candidate) {
        if (candidate == kInvalidFont || candidate >= d.faces.size()) return;
        const FaceEntry& face = d.faces[candidate];
        if (face.has_wght || face.color_capable || face.italic != base.italic) return;
        // Same family name is not enough: different font files/versions can
        // reorder glyph IDs, so blending their glyphs corrupts shapes.
        if (face.glyph_sig != base_sig) return;
        if (FontDb::lower_ascii(face.family) != family) return;
        const float w = float(face.weight);
        if (w <= plan.target && w > lower_w) {
            lower_w = w;
            lower = candidate;
        }
        if (w >= plan.target && w < upper_w) {
            upper_w = w;
            upper = candidate;
        }
    };
    for (auto it = d.families.lower_bound({family, {0, false}});
         it != d.families.end() && it->first.first == family; ++it) {
        consider(it->second);
    }
    consider(id);

    if (lower != kInvalidFont && upper != kInvalidFont && lower != upper &&
        lower_w < plan.target && plan.target < upper_w) {
        plan.low = lower;
        plan.high = upper;
        plan.mix = (plan.target - lower_w) / (upper_w - lower_w);
    } else if (lower != kInvalidFont) {
        plan.low = lower;
    } else if (upper != kInvalidFont) {
        plan.low = upper;
    }
    return plan;
}

} // namespace

bool rasterize(FontId id, uint32_t glyph, float px, GlyphBitmap& out, float weight,
               bool italic, float subpixel_x) {
    out = GlyphBitmap{};
    FontDb& d = db();
    FaceEntry* base = d.get(id);
    if (!base) return false;
    const float requested = weight > 0.0f ? weight : float(base->weight);
    const WeightPlan plan = plan_weight(id, *base, requested);

    if (plan.variable) {
        FaceEntry* face = d.get(plan.low);
        if (!face) return false;
        apply_ft_weight(*face, plan.target);
        set_face_size(*face, px);
        return rasterize_face(*face, glyph, px, out, 0.0f, italic, subpixel_x);
    }

    if (plan.high != kInvalidFont && plan.high != plan.low) {
        FaceEntry* low = d.get(plan.low);
        FaceEntry* high = d.get(plan.high);
        if (low && high && low->ft && high->ft &&
            glyph < FT_UInt(low->ft->num_glyphs) && glyph < FT_UInt(high->ft->num_glyphs)) {
            set_face_size(*low, px);
            set_face_size(*high, px);
            GlyphBitmap a;
            GlyphBitmap b;
            const bool ok_a = rasterize_face(*low, glyph, px, a, 0.0f, italic, subpixel_x);
            const bool ok_b = rasterize_face(*high, glyph, px, b, 0.0f, italic, subpixel_x);
            if (ok_a && ok_b && blend_gray_glyphs(a, b, plan.mix, out)) return true;
            if (ok_a) {
                out = std::move(a);
                return true;
            }
            if (ok_b) {
                out = std::move(b);
                return true;
            }
        }
    }

    FaceEntry* face = d.get(plan.low != kInvalidFont ? plan.low : id);
    if (!face) return false;
    if (face->has_wght) {
        apply_ft_weight(*face, plan.target);
        set_face_size(*face, px);
    } else if (!face->color_capable) {
        set_face_size(*face, px);
    }
    float synthetic_delta = 0.0f;
    if (!face->has_wght && !face->color_capable && plan.target > float(face->weight)) {
        synthetic_delta = plan.target - float(face->weight);
    }
    return rasterize_face(*face, glyph, px, out, synthetic_delta, italic, subpixel_x);
}

} // namespace bamboo::txt
