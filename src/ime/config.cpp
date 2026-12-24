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

#include <bamboo/ime/ImeConfig.hpp>

#include <bamboo/json/json.hpp>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace bamboo::ime {

namespace {

bool parse_bool_text(std::string_view raw, bool& out) {
    std::string v;
    for (char c : raw) v.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    if (v == "1" || v == "true" || v == "on" || v == "yes") {
        out = true;
        return true;
    }
    if (v == "0" || v == "false" || v == "off" || v == "no") {
        out = false;
        return true;
    }
    return false;
}

bool parse_int_text(std::string_view raw, int& out) {
    std::string v;
    for (char c : raw) {
        if (!std::isspace(static_cast<unsigned char>(c))) v.push_back(c);
    }
    if (v.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long parsed = std::strtol(v.c_str(), &end, 10);
    if (errno != 0 || !end || *end != '\0' || parsed < -2147483647L ||
        parsed > 2147483647L) {
        return false;
    }
    out = int(parsed);
    return true;
}

bool valid_id(std::string_view id) {
    if (id.empty()) return false;
    if (id.front() < 'a' || id.front() > 'z') return false;
    for (char c : id) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

bool read_string(const json::Value& v, std::string& out, std::string_view path,
                 std::string* error) {
    if (v.kind != json::Value::Kind::String) {
        if (error) *error = std::string(path) + " must be a string";
        return false;
    }
    out = v.string;
    return true;
}

bool read_bool(const json::Value& v, bool& out, std::string_view path,
               std::string* error) {
    if (v.kind != json::Value::Kind::Bool) {
        if (error) *error = std::string(path) + " must be a boolean";
        return false;
    }
    out = v.boolean;
    return true;
}

bool read_int(const json::Value& v, int& out, std::string_view path,
              std::string* error) {
    if (v.kind != json::Value::Kind::Number) {
        if (error) *error = std::string(path) + " must be a number";
        return false;
    }
    const double n = v.number;
    if (n != double(int(n))) {
        if (error) *error = std::string(path) + " must be an integer";
        return false;
    }
    out = int(n);
    return true;
}

bool parse_ime_object(const json::Value& obj, ImeConfig& out, std::string* error) {
    if (obj.kind != json::Value::Kind::Object) {
        if (error) *error = "ime config must be a JSON object";
        return false;
    }
    for (const auto& [key, value] : obj.object) {
        if (key == "enabled") {
            if (!read_bool(value, out.enabled, "ime.enabled", error)) return false;
        } else if (key == "backend") {
            if (!read_string(value, out.backend, "ime.backend", error)) return false;
        } else if (key == "auto_order") {
            if (value.kind != json::Value::Kind::Array) {
                if (error) *error = "ime.auto_order must be an array of strings";
                return false;
            }
            std::vector<std::string> order;
            for (const json::Value& item : value.array) {
                if (item.kind != json::Value::Kind::String) {
                    if (error) *error = "ime.auto_order entries must be strings";
                    return false;
                }
                order.push_back(item.string);
            }
            out.auto_order = std::move(order);
        } else if (key == "max_surrounding_chars") {
            if (!read_int(value, out.max_surrounding_chars,
                          "ime.max_surrounding_chars", error)) {
                return false;
            }
        } else if (key == "ibus") {
            if (value.kind != json::Value::Kind::Object) {
                if (error) *error = "ime.ibus must be an object";
                return false;
            }
            for (const auto& [ik, iv] : value.object) {
                if (ik == "address") {
                    if (!read_string(iv, out.ibus.address, "ime.ibus.address", error))
                        return false;
                } else if (ik == "service_name") {
                    if (!read_string(iv, out.ibus.service_name,
                                     "ime.ibus.service_name", error))
                        return false;
                } else if (ik == "object_path") {
                    if (!read_string(iv, out.ibus.object_path,
                                     "ime.ibus.object_path", error))
                        return false;
                } else if (ik == "client_name") {
                    if (!read_string(iv, out.ibus.client_name,
                                     "ime.ibus.client_name", error))
                        return false;
                } else if (ik == "connect_timeout_ms") {
                    if (!read_int(iv, out.ibus.connect_timeout_ms,
                                  "ime.ibus.connect_timeout_ms", error))
                        return false;
                } else if (ik == "call_timeout_ms") {
                    if (!read_int(iv, out.ibus.call_timeout_ms,
                                  "ime.ibus.call_timeout_ms", error))
                        return false;
                } else {
                    if (error) *error = "unknown key 'ime.ibus." + ik + "'";
                    return false;
                }
            }
        } else if (key == "preedit") {
            if (value.kind != json::Value::Kind::Object) {
                if (error) *error = "ime.preedit must be an object";
                return false;
            }
            for (const auto& [pk, pv] : value.object) {
                if (pk == "visible") {
                    if (!read_bool(pv, out.preedit.visible, "ime.preedit.visible",
                                   error))
                        return false;
                } else if (pk == "underline") {
                    if (!read_bool(pv, out.preedit.underline,
                                   "ime.preedit.underline", error))
                        return false;
                } else {
                    if (error) *error = "unknown key 'ime.preedit." + pk + "'";
                    return false;
                }
            }
        } else {
            if (error) *error = "unknown key 'ime." + key + "'";
            return false;
        }
    }
    return true;
}

} // namespace

ImeConfig ImeConfig::defaults() { return ImeConfig{}; }

bool ImeConfig::from_json_text(std::string_view json_text, ImeConfig& out,
                               std::string* error) {
    std::string parse_error;
    auto root_opt = json::Parser(json_text).parse(&parse_error);
    if (!root_opt) {
        if (error) *error = "invalid JSON: " + parse_error;
        return false;
    }
    const json::Value& root = *root_opt;
    if (root.kind != json::Value::Kind::Object) {
        if (error) *error = "ime config root must be an object";
        return false;
    }
    ImeConfig parsed = ImeConfig::defaults();
    if (const json::Value* ime_obj = root.get("ime")) {
        if (!parse_ime_object(*ime_obj, parsed, error)) return false;
    } else {
        if (!parse_ime_object(root, parsed, error)) return false;
    }
    if (!parsed.validate(error)) return false;
    out = std::move(parsed);
    return true;
}

bool ImeConfig::from_file(const std::string& path, ImeConfig& out,
                          std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open ime config '" + path + "'";
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::string text = buffer.str();
    std::string local_error;
    if (!from_json_text(text, out, &local_error)) {
        if (error) *error = path + ": " + local_error;
        return false;
    }
    return true;
}

bool ImeConfig::apply_env(std::string* error) {
    auto apply_bool = [&](const char* name, bool& slot) {
        if (const char* value = std::getenv(name)) {
            if (!parse_bool_text(value, slot)) {
                if (error) *error = std::string(name) + " expects a boolean";
                return false;
            }
        }
        return true;
    };
    auto apply_int = [&](const char* name, int& slot) {
        if (const char* value = std::getenv(name)) {
            if (!parse_int_text(value, slot)) {
                if (error) *error = std::string(name) + " expects an integer";
                return false;
            }
        }
        return true;
    };
    auto apply_string = [&](const char* name, std::string& slot) {
        if (const char* value = std::getenv(name)) slot = value;
    };

    if (!apply_bool("BAMBOO_IME", enabled)) return false;
    apply_string("BAMBOO_IME_BACKEND", backend);
    if (const char* order = std::getenv("BAMBOO_IME_AUTO_ORDER")) {
        std::vector<std::string> entries;
        std::string current;
        for (const char c : std::string_view(order)) {
            if (c == ',' || std::isspace(static_cast<unsigned char>(c))) {
                if (!current.empty()) {
                    entries.push_back(current);
                    current.clear();
                }
            } else {
                current.push_back(c);
            }
        }
        if (!current.empty()) entries.push_back(current);
        auto_order = std::move(entries);
    }
    apply_string("BAMBOO_IME_IBUS_ADDRESS", ibus.address);
    apply_string("BAMBOO_IME_IBUS_SERVICE_NAME", ibus.service_name);
    apply_string("BAMBOO_IME_IBUS_OBJECT_PATH", ibus.object_path);
    apply_string("BAMBOO_IME_IBUS_CLIENT_NAME", ibus.client_name);
    if (!apply_int("BAMBOO_IME_IBUS_CONNECT_TIMEOUT_MS", ibus.connect_timeout_ms))
        return false;
    if (!apply_int("BAMBOO_IME_IBUS_CALL_TIMEOUT_MS", ibus.call_timeout_ms))
        return false;
    if (!apply_bool("BAMBOO_IME_PREEDIT_VISIBLE", preedit.visible)) return false;
    if (!apply_bool("BAMBOO_IME_PREEDIT_UNDERLINE", preedit.underline)) return false;
    if (!apply_int("BAMBOO_IME_MAX_SURROUNDING_CHARS", max_surrounding_chars))
        return false;
    return validate(error);
}

bool ImeConfig::load_from_env(ImeConfig& out, std::string* error) {
    ImeConfig config = ImeConfig::defaults();
    if (const char* path = std::getenv("BAMBOO_IME_CONFIG")) {
        if (*path) {
            if (!ImeConfig::from_file(path, config, error)) return false;
        }
    }
    if (!config.apply_env(error)) return false;
    out = std::move(config);
    return true;
}

bool ImeConfig::validate(std::string* error) const {
    if (!valid_id(backend)) {
        if (error) *error = "ime.backend must match [a-z][a-z0-9_]*";
        return false;
    }
    if (auto_order.empty()) {
        if (error) *error = "ime.auto_order must not be empty";
        return false;
    }
    for (const std::string& id : auto_order) {
        if (!valid_id(id) || id == "auto") {
            if (error) *error = "ime.auto_order contains invalid backend '" + id + "'";
            return false;
        }
    }
    if (ibus.service_name.empty()) {
        if (error) *error = "ime.ibus.service_name must not be empty";
        return false;
    }
    if (ibus.object_path.empty() || ibus.object_path.front() != '/') {
        if (error) *error = "ime.ibus.object_path must start with '/'";
        return false;
    }
    if (ibus.client_name.empty()) {
        if (error) *error = "ime.ibus.client_name must not be empty";
        return false;
    }
    if (ibus.connect_timeout_ms < defaults::kCallTimeoutMinimumMs ||
        ibus.connect_timeout_ms > defaults::kCallTimeoutMaximumMs) {
        if (error) *error = "ime.ibus.connect_timeout_ms out of range";
        return false;
    }
    if (ibus.call_timeout_ms < defaults::kCallTimeoutMinimumMs ||
        ibus.call_timeout_ms > defaults::kCallTimeoutMaximumMs) {
        if (error) *error = "ime.ibus.call_timeout_ms out of range";
        return false;
    }
    if (max_surrounding_chars < 0) {
        if (error) *error = "ime.max_surrounding_chars must be >= 0";
        return false;
    }
    return true;
}

} // namespace bamboo::ime
