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

#include <bamboo/ime/ImeBackend.hpp>

#include <bamboo/core/log.hpp>
#include <bamboo/ime/IbusImeBackend.hpp>
#include <bamboo/ime/XimImeBackend.hpp>

#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::ime {

namespace {

struct RegistryState {
    std::mutex mutex{};
    std::map<std::string, ImeBackendFactory, std::less<>> factories{};
    bool builtins_ready = false;
};

RegistryState& registry_state() {
    static RegistryState state;
    return state;
}

void ensure_builtins() {
    RegistryState& state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.builtins_ready) return;
    state.builtins_ready = true;
    state.factories.emplace("none", [](const ImeConfig&) { return make_none_backend(); });
    state.factories.emplace("fake", [](const ImeConfig& cfg) { return make_fake_backend(cfg); });
    state.factories.emplace("ibus", [](const ImeConfig&) { return make_ibus_backend(); });
    state.factories.emplace("xim", [](const ImeConfig&) { return make_xim_backend(); });
#if defined(_WIN32)
    state.factories.emplace("windows",
                            [](const ImeConfig&) { return make_windows_backend(); });
#endif
#if defined(__APPLE__)
    state.factories.emplace("macos",
                            [](const ImeConfig&) { return make_macos_backend(); });
#endif
}

ImeBackendFactory find_factory(std::string_view id) {
    ensure_builtins();
    RegistryState& state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    const auto it = state.factories.find(id);
    return it == state.factories.end() ? ImeBackendFactory{} : it->second;
}

} // namespace

void ImeBackendRegistry::register_backend(std::string name, ImeBackendFactory factory) {
    ensure_builtins();
    RegistryState& state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.factories[std::move(name)] = std::move(factory);
}

bool ImeBackendRegistry::is_registered(std::string_view id) {
    if (id == "auto") return true;
    return bool(find_factory(id));
}

bool ImeBackendRegistry::available(std::string_view id) {
    if (id == "none" || id == "auto") return true;
    ImeBackendFactory factory = find_factory(id);
    if (!factory) return false;
    ImeConfig config = ImeConfig::defaults();
    std::unique_ptr<ImeBackend> backend = factory(config);
    return backend && backend->available();
}

std::vector<std::string> ImeBackendRegistry::names() {
    ensure_builtins();
    RegistryState& state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    std::vector<std::string> out;
    out.reserve(state.factories.size());
    for (const auto& [id, factory] : state.factories) {
        (void)factory;
        out.push_back(id);
    }
    return out;
}

std::unique_ptr<ImeBackend> ImeBackendRegistry::create(const std::string& id,
                                                      const ImeConfig& config,
                                                      std::string* error) {
    if (id == "auto") return resolve(config, error, nullptr);
    ImeBackendFactory factory = find_factory(id);
    if (!factory) {
        if (error) *error = "unknown IME backend '" + id + "'";
        return nullptr;
    }
    std::unique_ptr<ImeBackend> backend = factory(config);
    if (!backend) {
        if (error) *error = "IME backend '" + id + "' factory returned null";
        return nullptr;
    }
    if (!backend->available()) {
        if (error) *error = "IME backend '" + id + "' is not available on this host";
        return nullptr;
    }
    return backend;
}

std::unique_ptr<ImeBackend> ImeBackendRegistry::resolve(const ImeConfig& config,
                                                        std::string* error,
                                                        bool* used_fallback) {
    if (used_fallback) *used_fallback = false;
    std::string warning;

    auto try_auto = [&]() -> std::unique_ptr<ImeBackend> {
        for (const std::string& id : config.auto_order) {
            if (id == "auto") continue;
            if (id == "none") {
                auto none = make_none_backend();
                return none;
            }
            std::string create_error;
            if (auto backend = create(id, config, &create_error)) {
                return backend;
            }
            warning += (warning.empty() ? "" : "; ") + create_error;
        }
        return make_none_backend();
    };

    if (config.backend == "auto") {
        std::unique_ptr<ImeBackend> backend = try_auto();
        if (error) *error = backend && backend->name() != "none" ? "" : warning;
        return backend;
    }

    std::string requested_error;
    if (auto backend = create(config.backend, config, &requested_error)) {
        if (error) error->clear();
        return backend;
    }
    if (used_fallback) *used_fallback = true;
    if (error) {
        *error = requested_error + "; falling back to auto selection";
    }
    BAMBOO_WARN("ime: %s", requested_error.c_str());
    std::unique_ptr<ImeBackend> fallback = try_auto();
    if (error && !warning.empty()) *error += " (" + warning + ")";
    return fallback;
}

std::unique_ptr<ImeBackend> make_ibus_backend() { return std::make_unique<IbusImeBackend>(); }
std::unique_ptr<ImeBackend> make_xim_backend() { return std::make_unique<XimImeBackend>(); }

} // namespace bamboo::ime
