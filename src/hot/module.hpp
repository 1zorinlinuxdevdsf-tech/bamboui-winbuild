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
#include <bamboo/core/hot_module.hpp>

#include <memory>
#include <string>

namespace bamboo::hot {

// One loaded generation of an app module.
//
// Destroying it calls dlclose, which is only safe once no host state points
// into it: the frame pool (callbacks), timers and hover ids are cleared before
// a swap. The supervisor enforces that ordering.
class Module {
public:
    static std::unique_ptr<Module> load(const std::string& file, std::string* error);

    Module() = default;
    ~Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    Element build(Ui& ui) const { return m_build(ui); }
    void install(ComponentRegistry& registry) const {
        if (m_install) m_install(registry);
    }
    // The window and the theme this generation asks for, or nullptr when the
    // app does not describe them. Valid until the module is unmapped, so the
    // host copies both before retiring a generation.
    [[nodiscard]] const WindowOptions* window() const {
        return m_window ? m_window() : nullptr;
    }
    [[nodiscard]] const Theme* theme() const { return m_theme ? m_theme() : nullptr; }
    [[nodiscard]] const std::string& file() const { return m_file; }

private:
    void* m_handle = nullptr;
    InstallFn m_install = nullptr;
    BuildFn m_build = nullptr;
    WindowFn m_window = nullptr;
    ThemeFn m_theme = nullptr;
    std::string m_file{};
};

} // namespace bamboo::hot
