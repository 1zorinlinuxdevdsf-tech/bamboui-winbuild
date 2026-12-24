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

// BamboUI · Galería de animaciones
//
// Muestra TODOS los clips embebidos (los 13 históricos y los 66 nuevos) leyendo
// el catálogo de datos del runtime: ids, descripciones, disparadores, duración,
// canales e inspiración salen del JSON del clip, no de una lista en C++.

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · Galería de animaciones";
    options.width = 1320;
    options.height = 900;
    return options;
}

Theme bamboo_app_theme() { return anim_gallery::theme(); }

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), anim_gallery::build);
}
