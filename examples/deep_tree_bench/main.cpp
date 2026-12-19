// BamboUI · deterministic deep-tree stress benchmark scene.
//
// Same scene as the egui, iced, GPUI and Rune deep_tree_bench examples:
// 1080x760 window, seed 0x5EED1234, a 12-level recursive flex tree with
// 255 internal containers and 32 animated leaves (383 tree elements); 4 leaf texts rotate per tick.
// BENCH_ANIM=0 runs static; BENCH_ANIM=1 (default) rebuilds and reflows the
// whole tree at 60 Hz via request_repaint() (no paint-only shortcut).

#include <bamboo/bamboo.hpp>

#include <chrono>
#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI Deep Tree Benchmark";
    options.width = 1080;
    options.height = 760;
    return options;
}

Theme bamboo_app_theme() {
    Theme t = Theme::dark();
    t.bg = rgb(0x0B1018);
    t.surface = rgb(0x111A24);
    t.surface_alt = rgb(0x1C2836);
    t.fg = rgb(0xE8F1FA);
    t.fg_muted = rgb(0x8FA3B8);
    t.border = rgb(0x1E2C3B);
    t.primary = rgb(0x60A5FA);
    t.primary_fg = rgb(0x0B1018);
    return t;
}

int main() {
    deep_tree_bench_example::mark_start(std::chrono::steady_clock::now());
    return App::run(bamboo_app_window(), bamboo_app_theme(),
                    deep_tree_bench_example::build);
}
