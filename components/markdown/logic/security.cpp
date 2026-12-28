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

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace bamboo::markdown {

namespace {

std::string trim_copy(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' ||
                          s.front() == '\n')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' ||
                          s.back() == '\n')) s.remove_suffix(1);
    return std::string(s);
}

bool scheme_allowed(const SecurityOptions& policy, std::string_view scheme) {
    for (const std::string& allowed : policy.allowed_schemes) {
        if (allowed == scheme) return true;
    }
    return false;
}

std::vector<std::string> path_parts(std::string_view path) {
    std::vector<std::string> parts;
    size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && path[i] == '/') ++i;
        if (i >= path.size()) break;
        const size_t b = i;
        while (i < path.size() && path[i] != '/') ++i;
        parts.emplace_back(path.substr(b, i - b));
    }
    return parts;
}

} // namespace

bool is_safe_url(std::string_view href, const SecurityOptions& policy) {
    const std::string url = trim_copy(href);
    if (url.empty()) return true;
    for (unsigned char c : url) {
        if (c < 0x20 || c == 0x7F) return false;
    }
    // Anchors, fragments and relative paths have no scheme.
    size_t colon = std::string::npos;
    for (size_t i = 0; i < url.size(); ++i) {
        const char c = url[i];
        if (c == ':') {
            colon = i;
            break;
        }
        if (c == '/' || c == '?' || c == '#') break;
        if (i == 0) {
            if (!std::isalpha(static_cast<unsigned char>(c))) break;
        } else if (!std::isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '-' &&
                   c != '.') {
            break;
        }
    }
    if (colon == std::string::npos) {
        // Protocol-relative URLs ("//host") are external links.
        if (url.rfind("//", 0) == 0) return policy.allow_external_links;
        return true;
    }
    std::string scheme;
    for (char c : url.substr(0, colon)) {
        scheme.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    }
    if (scheme == "javascript" || scheme == "vbscript") return policy.allow_javascript_links;
    if (scheme == "data") return policy.allow_data_links;
    if (scheme == "file") return policy.allow_file_links && (scheme_allowed(policy, scheme) || true);
    if (scheme == "http" || scheme == "https") {
        if (!policy.allow_external_links) return false;
        if (policy.allowed_schemes.empty()) return true;
        return scheme_allowed(policy, scheme);
    }
    if (scheme == "wiki" || scheme == "footnote" || scheme == "tag") return true;
    if (policy.allowed_schemes.empty()) return false;
    return scheme_allowed(policy, scheme);
}

std::string resolve_sandbox_path(std::string_view base_path, std::string_view src,
                                 const SecurityOptions& policy) {
    if (src.empty()) return {};
    if (src.find('\0') != std::string_view::npos) return {};
    if (base_path.find('\0') != std::string_view::npos) return {};
    const bool absolute_src = src.front() == '/';
    const bool absolute_base = !base_path.empty() && base_path.front() == '/';

    if (!policy.sandbox_base_path) {
        if (base_path.empty() || absolute_src) {
            return trim_copy(src);
        }
        std::string joined(base_path);
        if (joined.back() != '/') joined.push_back('/');
        joined += std::string(src);
        return joined;
    }

    if (base_path.empty()) {
        // Normalize relative/absolute path; reject leading '..' escapes.
        const bool rooted = absolute_src;
        std::vector<std::string> stack;
        for (const std::string& part : path_parts(src)) {
            if (part == ".") continue;
            if (part == "..") {
                if (stack.empty()) return {};
                stack.pop_back();
            } else {
                stack.push_back(part);
            }
        }
        std::string out = rooted ? "/" : "";
        for (size_t i = 0; i < stack.size(); ++i) {
            if (i) out.push_back('/');
            out += stack[i];
        }
        return out;
    }

    if (absolute_src) return {};
    std::vector<std::string> stack;
    const std::vector<std::string> base_parts = path_parts(base_path);
    stack = base_parts;
    const size_t base_depth = stack.size();
    for (const std::string& part : path_parts(src)) {
        if (part == ".") continue;
        if (part == "..") {
            if (stack.size() <= base_depth) return {};
            stack.pop_back();
        } else {
            stack.push_back(part);
        }
    }
    std::string out = absolute_base ? "/" : "";
    for (size_t i = 0; i < stack.size(); ++i) {
        if (i) out.push_back('/');
        out += stack[i];
    }
    return out;
}

} // namespace bamboo::markdown
