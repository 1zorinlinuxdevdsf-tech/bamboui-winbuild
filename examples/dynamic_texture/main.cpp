#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI DynamicTexture";
    options.width = 920;
    options.height = 820;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x121212);
    t.surface = rgb(0x181818);
    t.surface_alt = rgb(0x262626);
    t.fg = rgb(0xFFFFFF);
    t.fg_muted = rgb(0xB3B3B3);
    t.border = rgb(0x282828);
    t.primary = rgb(0x1ED760);
    t.primary_fg = rgb(0x000000);
    return t;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), dynamic_texture_example::build);
}
