#pragma once
#include <string_view>

namespace bamboo::platform {

// Opens an http(s) or mailto URL with the operating system's handler.
// Returns false when the scheme is unsupported or the launcher cannot start.
bool open_url(std::string_view url);

} // namespace bamboo::platform
