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
