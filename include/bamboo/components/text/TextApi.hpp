#pragma once
#include <bamboo/components/text/TextTypes.hpp>
#include <string>
#include <string_view>

namespace bamboo::txt::api {

// Measure a single run of text with the default UI font.
Metrics measure(std::string_view value, float size);

// Measure with a wrap width (0 = single line / no wrapping).
Metrics measure(std::string_view value, float size, float max_width);

// Measure with an explicit font family + weight (empty family = default).
Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, FontWeight weight);

// Same, with an explicit italic style and NO markdown parsing: the value is
// measured as one literal run, marker characters included. Code surfaces
// (editor lines full of '*'/'_'/backticks) must measure through here - the
// markdown overloads above strip emphasis markers from their runs and
// under-measure such text.
Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, FontWeight weight, bool italic);

// Load a custom default font (TTF/OTF). Returns false if it cannot be parsed.
bool set_default_font(std::string_view path);

// Registers a font file's faces under their family names (any weight/style
// the file carries). TTC collections register every face inside.
bool load_font_file(std::string_view path);

// Scans the usual system font directories and registers every family found.
void scan_system_fonts();

// Sets the family used whenever a style names none. Empty clears it.
bool set_default_family(std::string_view family);

// Downloads a Google Fonts css2 stylesheet, fetches its TTF faces (cached
// under ~/.cache/bamboo/fonts) and registers them. Returns false when the
// network/OpenSSL path is unavailable or nothing could be loaded.
bool load_google_fonts(std::string_view css_url);

// Global multiplier for UI text (accessibility / zoom).
void set_text_scale(float scale);
float text_scale();

} // namespace bamboo::txt::api
