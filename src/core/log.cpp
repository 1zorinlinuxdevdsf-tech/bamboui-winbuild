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

#include <bamboo/core/log.hpp>

#include <cstring>
#include <string>
#include <utility>

namespace bamboo {

namespace {
std::function<void(LogLevel, std::string_view)> g_sink;
}

void set_log_sink(std::function<void(LogLevel, std::string_view)> sink) {
    g_sink = std::move(sink);
}

void log_message(LogLevel level, const char* fmt, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    // Console output is intentionally quiet; only the startup timing line
    // and errors are printed. Errors must stay loud: a silent validation
    // failure otherwise looks like a black frame with no culprit.
    const bool is_startup = (level == LogLevel::Info) &&
                            (std::strstr(buffer, "Startup:") != nullptr);
    if (is_startup) {
        std::fprintf(stderr, "[bamboo INFO ] %s\n", buffer);
    } else if (level == LogLevel::Error) {
        std::fprintf(stderr, "[bamboo ERROR] %s\n", buffer);
    }
    if (g_sink) g_sink(level, buffer);
}

} // namespace bamboo
