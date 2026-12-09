// BamboUI · text example
//
// This file is the app, not window plumbing: it says which window to open,
// which theme to run with, and where the UI lives. The core builds the window
// from that description. Everything here is app code like the view, so a
// reloadable build recompiles it too and re-applies the window and the theme
// to the window that is already open.

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

// The window this app asks for. Editing the title or the size re-applies them
// without restarting and without losing the state of the view.
WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · text + input";
    options.width = 900;
    options.height = 600;
    return options;
}

// The theme every component reads. Icons in this window are compile-time
// constants from the generated package header, so no runtime node_modules scan
// is needed at startup; runtime names still work through icon::load_node_modules().
Theme bamboo_app_theme() {
    // The example is intentionally monochrome: no green accent, no blue tint.
    Theme mono = Theme::dark();
    mono.bg = rgb(0x0B0B0B);
    mono.surface = rgb(0x151515);
    mono.surface_alt = rgb(0x202020);
    mono.fg = rgb(0xF5F5F5);
    mono.fg_muted = rgb(0x9E9E9E);
    mono.border = rgb(0x333333);
    mono.primary = colors::white;
    mono.primary_fg = colors::black;
    mono.danger = rgb(0xD4D4D4);
    mono.success = colors::white;
    return mono;
}

// Wires the three together. No paths and no reload flags: the build decides how
// the view is delivered, and this stays an ordinary program.
int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), bamboo_app_view);
}
