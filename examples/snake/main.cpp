// BamboUI · Snake
//
// A small playable Snake built entirely with public BamboUI APIs: layout,
// shapes/rounded boxes, gradients, shadows, text, timers and key events.
// No engine or component code is modified for this example.

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · Snake";
    options.width = 1080;
    options.height = 760;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x070B10);
    t.surface = rgb(0x0E151C);
    t.surface_alt = rgb(0x16212B);
    t.fg = rgb(0xEAF7EF);
    t.fg_muted = rgb(0x7E93A3);
    t.border = rgb(0x22313D);
    t.primary = rgb(0x4ADE80);
    t.primary_fg = rgb(0x052E16);
    t.success = rgb(0xA3E635);
    t.danger = rgb(0xFB7185);
    t.shadow_color = rgba(0x000000, 170);
    return t;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), snake_example::build);
}
