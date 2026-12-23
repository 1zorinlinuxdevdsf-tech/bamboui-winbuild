#pragma once
#include <bamboo/platform/desktop/Backend.hpp>

#include <memory>

namespace bamboo::desktop::detail {
// Appends a backend to the process registry. Called by platform registration
// hooks at first use (ensure_platform_backends_registered).
void register_backend(std::unique_ptr<DesktopBackend> backend);
} // namespace bamboo::desktop::detail
