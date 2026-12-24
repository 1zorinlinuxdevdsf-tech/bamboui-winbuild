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
#include <string>
#include <string_view>
#include <vector>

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

// Precise numeric weight overloads (CSS 1..1000, e.g. 425, 550).
Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, float weight);
Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, float weight, bool italic);

// Load a custom default font (TTF/OTF). Returns false if it cannot be parsed.
bool set_default_font(std::string_view path);

// Registers a font file's faces under their family names (any weight/style
// the file carries). TTC collections register every face inside.
bool load_font_file(std::string_view path);

// Scans the usual system font directories and registers every family found.
void scan_system_fonts();

// Incremental variant of scan_system_fonts() for UI-thread scheduling: it
// enumerates the system font files once, registers at most `max_files` faces
// per call and returns true while work remains. Call it from the UI thread
// (the font database is not thread-safe), typically from a short timer chain,
// so startup stays responsive.
bool scan_system_fonts_step(std::size_t max_files);

// Sets the family used whenever a style names none. Empty clears it.
bool set_default_family(std::string_view family);

// Resolves a Google Fonts css2 stylesheet to local cached TTF paths without
// touching the live text database. Safe to call from a worker thread. With
// allow_network=false it only reads the local cache and never blocks on I/O;
// with true it downloads the CSS/TTF files into ~/.cache/bamboo/fonts first.
bool resolve_google_font_files(std::string_view css_url, bool allow_network,
                               std::vector<std::string>& out_paths);

// Downloads a Google Fonts css2 stylesheet, fetches its TTF faces (cached
// under ~/.cache/bamboo/fonts) and registers them. Returns false when the
// network/OpenSSL path is unavailable or nothing could be loaded.
bool load_google_fonts(std::string_view css_url);

// Global multiplier for UI text (accessibility / zoom).
void set_text_scale(float scale);
float text_scale();

} // namespace bamboo::txt::api
