// BamboUI · devtools
//
// This is the inspector window: a separate process, born from the app that
// wants to be inspected, built with the same framework and theme as any other
// BamboUI app. It receives only what the core publishes — the laid-out tree and
// log lines — over the port the app passes on its command line.

#include "client.hpp"
#include "view.hpp"

#include <bamboo/bamboo.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    int port = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "--port=", 7) == 0) {
            port = std::atoi(argv[i] + 7);
        }
    }
    if (port <= 0) {
        std::fprintf(stderr, "bamboo_devtools: --port=<n> is required\n");
        return 2;
    }

    devtools_app::client().connect(port);

    bamboo::WindowOptions options;
    options.title = "BamboUI · devtools";
    options.width = 1180;
    options.height = 720;

    const int code = bamboo::App::run(options, bamboo::Theme::dark(), devtools_app::view);
    devtools_app::client().stop();
    return code;
}
