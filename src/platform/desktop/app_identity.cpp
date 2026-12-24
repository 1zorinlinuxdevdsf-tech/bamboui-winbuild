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

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <atomic>
#include <cctype>

namespace bamboo::desktop {

namespace {

std::atomic<const AppIdentity*> g_embedded_identity{nullptr};

bool is_id_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-';
}

bool is_valid_segment(std::string_view segment) {
    if (segment.empty()) return false;
    const unsigned char first = static_cast<unsigned char>(segment[0]);
    if (!(std::isalpha(first) || segment[0] == '_')) return false;
    for (char c : segment) {
        if (!is_id_char(c)) return false;
    }
    return true;
}

} // namespace

bool valid_app_id(std::string_view app_id, std::string* reason) {
    if (app_id.empty()) {
        if (reason) *reason = "app id must not be empty";
        return false;
    }
    if (app_id.size() > defaults::max_app_id_length) {
        if (reason) *reason = "app id is longer than " + std::to_string(defaults::max_app_id_length) + " characters";
        return false;
    }
    if (app_id.ends_with(".desktop")) {
        if (reason) *reason = "app id must not include the .desktop suffix";
        return false;
    }
    std::size_t start = 0;
    int segments = 0;
    while (start <= app_id.size()) {
        const std::size_t dot = app_id.find('.', start);
        const std::size_t end = dot == std::string_view::npos ? app_id.size() : dot;
        if (!is_valid_segment(app_id.substr(start, end - start))) {
            if (reason) {
                *reason = "app id must be reverse-DNS with dot-separated segments "
                          "([A-Za-z_][A-Za-z0-9_-]*), without the .desktop suffix";
            }
            return false;
        }
        ++segments;
        if (dot == std::string_view::npos) break;
        start = dot + 1;
    }
    if (segments < 2) {
        if (reason) *reason = "app id must be reverse-DNS (at least two dot-separated segments)";
        return false;
    }
    return true;
}

bool valid_icon_name(std::string_view name, std::string* reason) {
    if (name.empty()) {
        if (reason) *reason = "icon name must not be empty";
        return false;
    }
    for (char c : name) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!(std::isalnum(uc) || c == '_' || c == '-' || c == '.')) {
            if (reason) *reason = "icon name may only contain [A-Za-z0-9_.-]";
            return false;
        }
    }
    if (name.find('.') == 0 || name.find("..") != std::string_view::npos) {
        if (reason) *reason = "icon name must not start with '.' or contain '..'";
        return false;
    }
    return true;
}

std::string derive_wm_class(std::string_view app_id) {
    // Last reverse-DNS segment, e.g. com.scrakk.LuxuryCam -> LuxuryCam.
    const std::size_t dot = app_id.rfind('.');
    if (dot == std::string_view::npos || dot + 1 >= app_id.size()) {
        return std::string(app_id);
    }
    return std::string(app_id.substr(dot + 1));
}

std::string resolved_wm_class(const AppIdentity& identity) {
    return identity.wm_class.empty() ? derive_wm_class(identity.app_id)
                                     : identity.wm_class;
}

std::string resolved_icon_name(const AppIdentity& identity) {
    return identity.icon.name.empty() ? identity.app_id : identity.icon.name;
}

std::string desktop_file_name(std::string_view app_id) {
    std::string out(app_id);
    out += ".desktop";
    return out;
}

std::string metainfo_file_name(std::string_view app_id) {
    std::string out(app_id);
    out += ".metainfo.xml";
    return out;
}

WindowIdentityHints window_identity_hints(const AppIdentity& identity) {
    WindowIdentityHints hints;
    hints.x11_class_name = resolved_wm_class(identity);
    hints.x11_instance_name = hints.x11_class_name;
    hints.wayland_app_id = identity.app_id;
    hints.win32_app_user_model_id = identity.app_id;
    hints.desktop_file = desktop_file_name(identity.app_id);
    hints.icon_name = resolved_icon_name(identity);
    return hints;
}

const AppIdentity* embedded_app_identity() {
    return g_embedded_identity.load(std::memory_order_acquire);
}

void set_embedded_app_identity(const AppIdentity* identity) {
    g_embedded_identity.store(identity, std::memory_order_release);
}

} // namespace bamboo::desktop
