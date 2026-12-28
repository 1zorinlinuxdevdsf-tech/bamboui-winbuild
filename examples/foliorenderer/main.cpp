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

// FolioRenderer · reference dimensions, theme and capture entry point.

#include <bamboo/bamboo.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/embedded.hpp>
#include <bamboo/platform/desktop/IconImage.hpp>

#include "view.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

constexpr int kReferenceWidth = 1195;
constexpr int kReferenceHeight = 751;

// Arial and Liberation Sans are metric- and shape-compatible for this page;
// the bundled Liberation Sans keeps the capture identical on every machine.
std::string find_font() {
    std::vector<std::string> candidates;
    if (const char* env = std::getenv("FOLIO_FONT"); env && *env) candidates.emplace_back(env);

    std::error_code ec;
    const auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) {
        const auto dir = exe.parent_path();
        candidates.push_back((dir / "assets/fonts/LiberationSans-Regular.ttf").string());
        candidates.push_back((dir / "folio_assets/fonts/LiberationSans-Regular.ttf").string());
        candidates.push_back((dir / "../examples/foliorenderer/assets/fonts/LiberationSans-Regular.ttf").string());
    }
#ifdef BAMBOO_FOLIO_SOURCE_DIR
    candidates.push_back(std::string(BAMBOO_FOLIO_SOURCE_DIR) +
                         "/assets/fonts/LiberationSans-Regular.ttf");
#endif
    candidates.emplace_back("examples/foliorenderer/assets/fonts/LiberationSans-Regular.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf");
    candidates.emplace_back("/usr/share/fonts/truetype/croscore/Arimo-Regular.ttf");
    candidates.emplace_back("C:/Windows/Fonts/arial.ttf");
    candidates.emplace_back("/System/Library/Fonts/Supplemental/Arial.ttf");

    for (const std::string& path : candidates) {
        if (std::filesystem::is_regular_file(path, ec)) return path;
    }
    return {};
}

void configure_text() {
    const std::string font = find_font();
    if (!font.empty()) {
        txt::api::set_default_font(font);
    } else {
        std::fprintf(stderr, "foliorenderer: no Liberation Sans/Arial font found; using embedded Inter\n");
    }
}

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Diario";
    options.width = kReferenceWidth;
    options.height = kReferenceHeight;
    options.native_titlebar = false;
    options.vsync = true;
    options.font_path = find_font();
    return options;
}

Theme bamboo_app_theme() {
    Theme theme = Theme::dark();
    theme.bg = rgb(0x171717);
    theme.surface = rgb(0x171717);
    theme.surface_alt = rgb(0x202020);
    theme.fg = rgb(0xFFFFFF);
    theme.fg_muted = rgb(0xAEAEAE);
    theme.border = rgb(0x2A2A2A);
    theme.primary = rgb(0xFFFFFF);
    theme.primary_fg = rgb(0x101010);
    return theme;
}

int capture_png(const std::string& path, int width, int height) {
    configure_text();
    auto app = Embedded::offscreen(bamboo_app_theme(), bamboo_app_view);
    if (!app) {
        std::fprintf(stderr, "foliorenderer: offscreen renderer unavailable\n");
        return 1;
    }
    std::vector<std::uint8_t> rgba = app->render(width, height);
    if (rgba.size() != std::size_t(width) * std::size_t(height) * 4u) {
        std::fprintf(stderr, "foliorenderer: offscreen render failed\n");
        return 1;
    }
    desktop::IconBitmap bitmap;
    bitmap.width = width;
    bitmap.height = height;
    bitmap.rgba = std::move(rgba);
    std::vector<std::uint8_t> png;
    std::string error;
    if (!desktop::encode_png_bitmap(bitmap, png, &error)) {
        std::fprintf(stderr, "foliorenderer: PNG encode failed: %s\n", error.c_str());
        return 1;
    }
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
    if (!out) {
        std::fprintf(stderr, "foliorenderer: cannot write %s\n", path.c_str());
        return 1;
    }
    std::printf("foliorenderer: wrote %dx%d capture to %s\n", width, height, path.c_str());
    return 0;
}

void print_usage(const char* argv0) {
    std::printf("usage: %s [--capture <out.png> [width height]]\n"
                "  no arguments      open the 1195x751 desktop window\n"
                "  --capture out.png render one headless reference frame and exit\n",
                argv0);
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
        print_usage(argv[0]);
        return 0;
    }
    if (argc >= 3 && std::string(argv[1]) == "--capture") {
        int width = kReferenceWidth;
        int height = kReferenceHeight;
        if (argc >= 5) {
            width = std::atoi(argv[3]);
            height = std::atoi(argv[4]);
        }
        return capture_png(argv[2], width, height);
    }
    configure_text();
    return App::run(bamboo_app_window(), bamboo_app_theme(), bamboo_app_view);
}
