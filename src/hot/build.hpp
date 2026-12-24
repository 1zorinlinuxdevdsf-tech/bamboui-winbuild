// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
