#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · border resize";
    options.width = 800;
    options.height = 500;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x1E1E1E);
    t.surface = rgb(0x2A2A2A);
    t.surface_alt = rgb(0x333333);
    t.fg = rgb(0xEAEAEA);
    t.fg_muted = rgb(0x9E9E9E);
    t.border = rgb(0x555555);
    return t;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), bamboo_app_view);
}