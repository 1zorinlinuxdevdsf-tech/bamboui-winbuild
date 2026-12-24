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
#include <bamboo/components/text/TextTypes.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Internal text stack. Public surface lives in
// include/bamboo/components/text/{TextApi,TextSyntax,TextTypes}.hpp
namespace bamboo::txt {

using FontId = uint32_t;
inline constexpr FontId kInvalidFont = 0xFFFFFFFFu;

// Fine-weight cache key: CSS weight 1..1000 quantized to 1/4 units.
inline uint16_t weight_quantized(float weight) {
    if (!(weight > 0.0f)) weight = 400.0f;
    if (weight < 1.0f) weight = 1.0f;
    else if (weight > 1000.0f) weight = 1000.0f;
    return uint16_t(int(weight * 4.0f + 0.5f));
}
inline float weight_dequantized(uint16_t q) { return float(q) * 0.25f; }

struct FontMetrics {
    float ascent = 0.0f;
    float descent = 0.0f;
    float line_height = 0.0f;
};

struct GlyphBitmap {
    int width = 0;
    int height = 0;
    int bearing_x = 0;
    int bearing_y = 0;
    float advance = 0.0f;
    bool color = false; // true: premultiplied RGBA color glyph (emoji)
    float scale_factor = 1.0f; // rasterized strike size / requested size (color)
    int channels = 1; // 1 = grayscale coverage, 3 = horizontal LCD (RGB)
    std::vector<uint8_t> pixels;
};

struct ShapedGlyph {
    uint32_t glyph = 0;
    float x = 0.0f;
    float advance = 0.0f;
    uint32_t cluster = 0; // byte offset returned by HarfBuzz
    // Face that produced this glyph when it is not the run's font (script
    // fallback: Inter ships no Hebrew/Arabic). kInvalidFont = the run's font.
    FontId font = kInvalidFont;
};

struct ShapedRun {
    std::vector<ShapedGlyph> glyphs;
    float width = 0.0f;
};

struct PlacedGlyph {
    uint32_t glyph = 0;
    float x = 0.0f;       // pen position relative to line start
    float advance = 0.0f; // advance of this glyph (for ellipsis trimming)
    uint32_t run = 0;     // index into TextProps::runs
    uint32_t byte = 0;    // cumulative visual UTF-8 offset across all runs
    FontId font = kInvalidFont; // fallback face, kInvalidFont = the run's font
};

// Horizontal extent of one run on a line, including its spaces. Used for
// inline-code backgrounds and underline/strikethrough decorations.
struct LineSpan {
    float x = 0.0f;
    float width = 0.0f;
    uint32_t run = 0;
};

struct Line {
    std::vector<PlacedGlyph> glyphs;
    std::vector<LineSpan> spans;
    float width = 0.0f;
    float baseline = 0.0f;
    uint32_t start = 0; // first byte represented by this line
    uint32_t end = 0;   // exclusive byte after the line break
};

struct Layout {
    std::vector<Line> lines;
    float width = 0.0f;
    float height = 0.0f;
    float line_height = 0.0f;
    uint32_t text_length = 0; // visual offsets are [0, text_length)
};

bool init();
FontId default_font();
// Id of the font embedded in the binary. The baked glyph atlas was rasterized
// with it, so its pre-baked entries are only valid for this face. Loading it is
// lazy: a custom default font may be installed before anything asks.
FontId embedded_font();
FontId load_font(std::string_view path);
bool set_default_font(std::string_view path);
// System face that can draw `codepoint`, or kInvalidFont. Lazily loads the
// Noto Hebrew/Arabic faces the first time a missing glyph is seen.
FontId fallback_font(uint32_t codepoint);

// Family registry: every loaded face registers under its family name with
// (weight, italic) from its style metadata. Resolution picks the nearest
// weight/style; unknown families resolve to kInvalidFont.
FontId font_for_family(std::string_view family, int weight, bool italic);
// Empty family falls back to the registered default family.
FontId font_for_family_or_default(std::string_view family, int weight, bool italic);
// Monotonic counter bumped whenever a face is registered (load/scan/fetch).
uint64_t font_generation();
bool load_google_fonts(std::string_view css_url);
bool resolve_google_font_files(std::string_view css_url, bool allow_network,
                               std::vector<std::string>& out_paths);
bool load_font_file(std::string_view path);
void scan_system_fonts();
bool scan_system_fonts_step(std::size_t max_files);
bool set_default_family(std::string_view family);
FontId default_family_font(int weight, bool italic);

FontMetrics font_metrics(FontId id, float px);
ShapedRun shape(FontId id, float px, std::string_view utf8, float weight = 0.0f);
// Cell-mode shaping: ligatures and contextual alternates disabled so every
// grapheme cluster produces its own glyph, positioned by the cell layout.
ShapedRun shape_cells(FontId id, float px, std::string_view utf8, float weight = 0.0f);
// Rasterizes one glyph. `subpixel_x` is the fractional pen position inside
// the device pixel (0..1) used for subpixel positioning; the bitmap is
// rendered as if the pen were at that offset so it stays crisp.
// `weight` is a precise CSS numeric weight (1..1000): variable fonts set
// their wght axis, static families blend adjacent faces, and single static
// faces use calibrated synthetic emboldening.
bool rasterize(FontId id, uint32_t glyph, float px, GlyphBitmap& out,
               float weight = 400.0f, bool italic = false,
               float subpixel_x = 0.0f);

// Returns a reference into the content cache (valid until that entry is
// evicted; callers must not hold it across further layout() calls).
const Layout& layout(FontId id, const TextProps& props, std::string_view utf8,
                     float max_width);
Metrics measure(FontId id, const TextProps& props, std::string_view utf8, float max_width);

// Caret/selection helpers. `caret_at` snaps to the nearest character boundary
// on the line under y (local to the text block), which keeps mouse selection
// discrete instead of a free-floating pixel range.
struct CaretPosition {
    size_t line = 0;
    float x = 0.0f;
    float y = 0.0f;
};
CaretPosition caret_position(const Layout& layout, uint32_t byte);
float caret_x(const Layout& layout, uint32_t byte);
uint32_t caret_at(FontId id, const TextProps& props, std::string_view utf8, float max_width,
                  float x, float y = 0.0f);

TextProps props_from_style(const Style& style, float resolved_size, std::string_view utf8);

} // namespace bamboo::txt
