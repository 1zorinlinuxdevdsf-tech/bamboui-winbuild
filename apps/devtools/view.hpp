#pragma once
#include <bamboo/bamboo.hpp>

namespace devtools_app {

// Root view of the inspector window. Reads the newest snapshot the app
// published and repaints only when that data or the user's selection changed.
bamboo::Element view(bamboo::Ui& ui);

} // namespace devtools_app
