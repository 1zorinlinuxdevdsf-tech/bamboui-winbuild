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
#include <bamboo/component/registry.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>

namespace bamboo {
class Ui;
}

// Contract between the core and a reloadable app module. A module is an
// ordinary shared object; the core resolves these symbols by name and never
// depends on how the module was produced.
//
// The view is required. The window and the theme are optional: an app that
// describes them (see bamboo_app_window / bamboo_app_theme below) gets them
// re-read after every reload, so editing its own main.cpp — title, size, tokens
// — is applied to the window that is already open.
namespace bamboo::hot {

inline constexpr const char* kSymbolAbi = "bamboo_module_abi";
inline constexpr const char* kSymbolFrame = "bamboo_module_frame";
inline constexpr const char* kSymbolInstall = "bamboo_module_install";
inline constexpr const char* kSymbolBuild = "bamboo_module_build";
inline constexpr const char* kSymbolWindow = "bamboo_module_window";
inline constexpr const char* kSymbolTheme = "bamboo_module_theme";

// Implementation the running process compiled for an app function, or nullptr
// when the function still lives in the module the loader mapped.
void* lookup_live(const char* name);

// Replaces (or sets for the first time) the implementation of `name`. The host
// calls this after a successful in-process compile, on the thread that owns the
// frame loop; the string is copied.
void publish_live(const char* name, void* address);

// Forgets every replacement, so the module's own code runs again.
void clear_live();

// The implementation of an app function to call right now.
//
// This is the whole point of compiling in process: the contract entry asks for
// the newest version of the view instead of calling the copy that was linked
// into the module, so a reload is a pointer store and not a link plus a
// dlopen. With no session running it returns `original` unchanged — the same
// call, no branching the app can observe.
template <class Fn>
inline Fn live(const char* name, Fn original) {
    void* replacement = lookup_live(name);
    return replacement ? reinterpret_cast<Fn>(replacement) : original;
}

using AbiFn = const char* (*)();
using FrameFn = const void* (*)();
using InstallFn = void (*)(ComponentRegistry&);
using BuildFn = Element (*)(Ui&);
using WindowFn = const WindowOptions* (*)();
using ThemeFn = const Theme* (*)();

} // namespace bamboo::hot

namespace bamboo {

// What an app may describe about itself, instead of configuring it inside main
// and freezing it at startup. They are ordinary functions with no knowledge of
// reloading: the build helper exports them from the module, and the host reads
// them back after a swap. An app that does not define them simply keeps the
// window and the theme it started with.
//
//     WindowOptions bamboo_app_window();
//     Theme bamboo_app_theme();

} // namespace bamboo

// Modules are compiled with hidden visibility so their internals never
// interpose on the host (or on the copy of the view the app keeps as a
// fallback). Only the contract symbols are exported.
#if defined(_WIN32) || defined(_MSC_VER)
#define BAMBOO_MODULE_EXPORT extern "C" __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define BAMBOO_MODULE_EXPORT extern "C" __attribute__((visibility("default")))
#else
#define BAMBOO_MODULE_EXPORT extern "C"
#endif
