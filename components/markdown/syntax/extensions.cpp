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

#include "syntax_internal.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <atomic>

namespace bamboo::markdown {

namespace {
std::atomic<uint64_t> g_extension_generation{1};
}

void ExtensionRegistry::add(MarkdownExtension extension) {
    g_extension_generation.fetch_add(1, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(m_mutex);
    for (MarkdownExtension& existing : m_extensions) {
        if (!extension.name.empty() && existing.name == extension.name) {
            existing = std::move(extension);
            return;
        }
    }
    m_extensions.push_back(std::move(extension));
}

void ExtensionRegistry::clear() {
    g_extension_generation.fetch_add(1, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_extensions.clear();
}

namespace detail {
uint64_t extension_generation() {
    return g_extension_generation.load(std::memory_order_relaxed);
}
} // namespace detail

std::vector<MarkdownExtension> ExtensionRegistry::snapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_extensions;
}

ExtensionRegistry& ExtensionRegistry::global() {
    static ExtensionRegistry registry;
    return registry;
}

void register_extension(MarkdownExtension extension) {
    ExtensionRegistry::global().add(std::move(extension));
}

void clear_extensions() { ExtensionRegistry::global().clear(); }

std::vector<MarkdownExtension> registered_extensions() {
    return ExtensionRegistry::global().snapshot();
}

namespace detail {

std::vector<MarkdownExtension> combined_extensions(const std::vector<MarkdownExtension>& local) {
    std::vector<MarkdownExtension> out = registered_extensions();
    out.insert(out.end(), local.begin(), local.end());
    return out;
}

std::function<Element(Ui&, const CodeBlockInfo&)> find_fence_renderer(
    std::string_view language, const std::vector<MarkdownExtension>& extensions) {
    for (auto it = extensions.rbegin(); it != extensions.rend(); ++it) {
        const auto found = it->fence_renderers.find(language);
        if (found != it->fence_renderers.end() && found->second) return found->second;
    }
    return {};
}

std::vector<Token> run_extensions_highlighter(std::string_view language,
                                              std::string_view code,
                                              const std::vector<MarkdownExtension>& extensions) {
    for (auto it = extensions.rbegin(); it != extensions.rend(); ++it) {
        if (it->highlighter) return it->highlighter(language, code);
    }
    return {};
}

} // namespace detail
} // namespace bamboo::markdown
