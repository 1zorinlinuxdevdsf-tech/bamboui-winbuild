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
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <string_view>

namespace bamboo {

enum class LogLevel { Trace, Info, Warn, Error };

void log_message(LogLevel level, const char* fmt, ...);

// Mirrors every formatted line after it is printed to stderr. The devtools
// console installs one; passing an empty function removes it. One sink at a
// time, always called on the logging thread.
void set_log_sink(std::function<void(LogLevel, std::string_view)> sink);

} // namespace bamboo

#define BAMBOO_TRACE(...) ::bamboo::log_message(::bamboo::LogLevel::Trace, __VA_ARGS__)
#define BAMBOO_INFO(...)  ::bamboo::log_message(::bamboo::LogLevel::Info, __VA_ARGS__)
#define BAMBOO_WARN(...)  ::bamboo::log_message(::bamboo::LogLevel::Warn, __VA_ARGS__)
#define BAMBOO_ERROR(...) ::bamboo::log_message(::bamboo::LogLevel::Error, __VA_ARGS__)
