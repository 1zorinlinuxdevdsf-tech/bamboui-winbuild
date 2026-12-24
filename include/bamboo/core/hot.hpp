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
#include <vector>

namespace bamboo::hot {

// Everything the runtime needs to know about one reloadable app module.
//
// This struct is filled by cmake/BambooHot.cmake into a generated translation
// unit that the app target compiles. Paths, target names and watch roots are
// therefore never hardcoded in the engine: the build system is the only place
// that knows where the module lands and how to rebuild it.
struct Config {
    bool enabled = false;
    // How an edit becomes code again. "build" runs the build system, links the
    // module and swaps it; "repl" compiles inside this process and replaces the
    // functions that changed. Both end in the same live view.
    std::string engine{"build"};
    // Name of the app's view function, as written in its source. The module's
    // contract entry calls through it, so the host can point it somewhere else.
    std::string entry{};
    int cxx_standard = 20;
    std::string module_path{};        // artifact produced by build_target
    std::string build_dir{};          // directory that owns the build system
    std::string build_target{};       // target that relinks module_path
    std::string stage_dir{};          // private copies of each generation
    // The generator's own tool (ninja, make). Running it directly skips the
    // `cmake --build` wrapper, which only re-checks the generator first. Empty
    // means "ask cmake", which works for every generator.
    std::string build_tool{};
    std::vector<std::string> watch{}; // source roots to watch for edits
    // Everything the in-process compiler needs to see the app exactly as the
    // module was built: its sources in a stable order, the include path, the
    // defines and the framework headers that are parsed once per session. All
    // of it is generated from the app's own target, never written by hand.
    std::vector<std::string> sources{};
    std::vector<std::string> include_dirs{};
    std::vector<std::string> defines{};
    std::vector<std::string> headers{};
    double debounce_ms = 90.0;        // quiet period after the last edit
    double poll_ms = 120.0;           // idle wake-up while the window is open
};

using ConfigProvider = const Config* (*)();

// Exported by the generated app unit (bamboo_hot_enable turns on ENABLE_EXPORTS
// so the shared core can resolve it). The weak reference is the whole opt-in:
// an app built without the helper simply resolves to nullptr and runs normally.
#if defined(__GNUC__) || defined(__clang__)
extern "C" const Config* bamboo_hot_config() __attribute__((weak));
#else
extern "C" const Config* bamboo_hot_config();
#endif

// Configuration of the running app, or nullptr for an ordinary build.
const Config* config();

// Identity of the public headers this core was compiled from. Every module
// exports the same string; a mismatch means the core changed underneath the
// swap, so the module is rejected instead of crossing a broken layout.
const char* abi_hash();

// Where the last reload spent its time. A reload is only as fast as its
// slowest phase, so these are reported per phase instead of as one number.
struct Status {
    bool active = false;
    const char* phase = "idle";
    int generation = 0;
    int units = 0;           // translation units (or files) the last reload emitted
    int chunks = 0;          // top-level declarations it re-parsed
    double detect_ms = 0.0;  // edit → compiler started (debounce + wake-up)
    double compile_ms = 0.0; // compiler, summed over the units it rebuilt
    double link_ms = 0.0;    // link of the module
    double build_ms = 0.0;   // whole build invocation
    double swap_ms = 0.0;    // staging + dlopen + contract check
    double total_ms = 0.0;   // edit → new generation ready to be painted
    double last_build_ms = 0.0;
    double last_swap_ms = 0.0;
    std::string error{};
    std::string module{};
};

} // namespace bamboo::hot
