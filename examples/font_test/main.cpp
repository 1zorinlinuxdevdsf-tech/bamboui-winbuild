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

// BamboUI · font test harness
//
// One window per environment:
//   FONT_FAMILY   family name to render with (required)
//   FONT_CSS_URL  Google Fonts css2 URL to load first (optional)
//   FONT_FILE     local font file to load instead of / besides the URL
// The view shows weight variants plus emoji so color glyphs and family
// resolution can be verified from a screenshot.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/text/TextApi.hpp>

#include "view.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    const char* family = std::getenv("FONT_FAMILY");
    options.title = std::string("BamboUI · font test: ") + (family ? family : "?");
    options.width = 1100;
    options.height = 700;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x101418);
    t.surface = rgb(0x1A2027);
    t.surface_alt = rgb(0x232C36);
    t.fg = rgb(0xE6EDF3);
    t.fg_muted = rgb(0x9FB0C3);
    t.border = rgb(0x33414F);
    t.primary = rgb(0x4CC2FF);
    return t;
}

int main() {
    txt::api::scan_system_fonts();
    if (const char* file = std::getenv("FONT_FILE")) {
        const bool ok = txt::api::load_font_file(file);
        std::fprintf(stderr, "[font_test] load_font_file(%s) = %d\n", file, ok ? 1 : 0);
    }
    if (const char* url = std::getenv("FONT_CSS_URL")) {
        const bool ok = txt::api::load_google_fonts(url);
        std::fprintf(stderr, "[font_test] load_google_fonts(%s) = %d\n", url, ok ? 1 : 0);
    }
    return App::run(bamboo_app_window(), bamboo_app_theme(), bamboo_app_view);
}
