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
