#pragma once
#include <bamboo/bamboo.hpp>

// Root view of this app. It is a plain function, so the whole UI can be
// recompiled and swapped while the window stays open. Nothing here knows that
// reloading exists: it reads and writes host state like any other view.
bamboo::Element bamboo_app_view(bamboo::Ui& ui);
