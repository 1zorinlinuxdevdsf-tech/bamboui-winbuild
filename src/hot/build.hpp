#pragma once
#include <string>

namespace bamboo::hot {

struct BuildResult {
    bool ok = false;
    int exit_code = 0;
    int units = 0;         // translation units this build recompiled
    double ms = 0.0;       // wall time of the whole build invocation
    double compile_ms = 0.0;
    double link_ms = 0.0;
    std::string log{};
};

// Rebuilds one target through the project's own build system.
//
// With `tool` (the generator's own ninja/make) the target is driven directly:
// `cmake --build` would only check the generator and then run the same thing.
// Without it, `cmake --build` keeps every generator working.
//
// Only the touched translation unit and the module link are repeated, which is
// what keeps a reload proportional to what was edited. With one file per card,
// editing a card recompiles that file and links.
BuildResult run_build(const std::string& build_dir, const std::string& target,
                      const std::string& tool = {});

} // namespace bamboo::hot
