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
