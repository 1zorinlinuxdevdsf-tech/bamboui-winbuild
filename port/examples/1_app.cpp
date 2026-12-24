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

// Standalone host for a ported UI.
//
// The porter emits UI-building code, not an application: this file is the
// window. It links against the already-built BamboUI library and hands the
// generated build_port() to App::run.

#include <bamboo/bamboo.hpp>

#include <cstdlib>

namespace ported {
// Defined in the generated 1.cpp (see `bui --port --web --to --native`).
bamboo::Element build_port(bamboo::Ui& ui, bamboo::Element root);
} // namespace ported

using namespace bamboo;

namespace {

Element ported_view(Ui& ui) {
    // The generated function fills the root it is given.
    return ported::build_port(ui, col().size_full());
}

} // namespace

namespace {

// Same host for any ported page: the window shape comes from the environment.
const char* env_or(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    return (value != nullptr && *value != '\0') ? value : fallback;
}

} // namespace

int main() {
    WindowOptions options;
    options.title = env_or("BUI_TITLE", "BamboUI · ported 1.html");
    options.width = std::atoi(env_or("BUI_WIDTH", "420"));
    options.height = std::atoi(env_or("BUI_HEIGHT", "560"));

    Theme theme = Theme::dark();
    return App::run(options, theme, ported_view);
}
