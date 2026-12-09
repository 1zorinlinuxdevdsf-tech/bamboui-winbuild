#pragma once
// Internal transport access shared by the inspector logic and the devtools
// module that owns the socket.

#include <string>

namespace bamboo::devtools::detail {

// Sends one command line to the inspector window (picker state, selection).
void send_to_window(std::string line);

// Pops one command the window sent back, oldest first.
bool take_command(std::string& line);

} // namespace bamboo::devtools::detail
