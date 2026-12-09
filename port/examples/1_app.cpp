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
