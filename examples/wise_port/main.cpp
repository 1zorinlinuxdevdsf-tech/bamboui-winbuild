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

// Hot-reload host for the ported Wise page.
//
// The porter writes page_port.cpp; this file is the stable host the hot reload
// system watches. `bamboo_app_view` is the module entry, so a regenerated page
// is picked up without recompiling the host by hand.
#include <bamboo/bamboo.hpp>

#include <bamboo/core/log.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace ported {
bamboo::Element build_port(bamboo::Ui& ui, bamboo::Element root);
}

using namespace bamboo;

Element bamboo_app_view(Ui& ui) {
    return ported::build_port(ui, col().size_full());
}

int main() {
    // The core only prints the startup timing by default. Mirror the reload
    // status so the iteration loop can measure each save.
    set_log_sink([](LogLevel level, std::string_view line) {
        if (level >= LogLevel::Warn || line.rfind("hot:", 0) == 0) {
            std::fprintf(stderr, "[%s] %.*s\n",
                         level >= LogLevel::Error ? "error" : level >= LogLevel::Warn ? "warn" : "hot",
                         int(line.size()), line.data());
        }
    });

    WindowOptions options;
    options.title = "Wise · portado a BamboUI";
    options.width = 1280;
    options.height = 800;
    // The page's own font (Inter variable) when the caller points at it.
    if (const char* font = std::getenv("WISE_FONT"); font != nullptr) {
        options.font_path = font;
    }
    return App::run(options, Theme::dark(), bamboo_app_view);
}
