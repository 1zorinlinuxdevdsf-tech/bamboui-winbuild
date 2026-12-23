// BamboUI · GPU / Canvas 2D / Scene3D / custom effects / ported components.
// Data-driven showcase: shader surface presets, a live Canvas2D, two Scene3D
// presets, three WGSL post-process chains and the five ported components.

#include <bamboo/bamboo.hpp>

#include "view.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "BamboUI · GPU / Canvas2D / Scene3D";
    options.width = 1320;
    options.height = 940;
    return options;
}

Theme bamboo_app_theme() { return gpu_showcase::theme(); }

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), gpu_showcase::build);
}
