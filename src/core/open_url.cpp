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

#include "open_url.hpp"

#include <bamboo/core/log.hpp>
#include <cctype>
#include <string>

#if defined(__linux__) || defined(__APPLE__)
#include <sys/wait.h>
#include <unistd.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

namespace bamboo::platform {

namespace {

bool starts_with_ci(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(text[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

bool supported_scheme(std::string_view url) {
    return starts_with_ci(url, "https://") || starts_with_ci(url, "http://") ||
           starts_with_ci(url, "mailto:");
}

#if defined(__linux__) || defined(__APPLE__)
bool spawn_detached(std::string_view program, std::string_view url) {
    const std::string target(url);
    const std::string command(program);

    const pid_t pid = fork();
    if (pid < 0) {
        BAMBOO_WARN("Link: cannot fork to open '%s'", target.c_str());
        return false;
    }
    if (pid == 0) {
        // Double fork so the launcher is reaped by init and never leaves a
        // zombie in the UI process.
        const pid_t grandchild = fork();
        if (grandchild == 0) {
            setsid();
            execlp(command.c_str(), command.c_str(), target.c_str(),
                   static_cast<char*>(nullptr));
            _exit(127);
        }
        _exit(grandchild < 0 ? 1 : 0);
    }

    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
#endif

} // namespace

bool open_url(std::string_view url) {
    if (!supported_scheme(url)) {
        BAMBOO_WARN("Link: unsupported URL scheme '%s'", std::string(url).c_str());
        return false;
    }

#if defined(__linux__)
    return spawn_detached("xdg-open", url);
#elif defined(__APPLE__)
    return spawn_detached("open", url);
#elif defined(_WIN32)
    const std::string target(url);
    const HINSTANCE result =
        ShellExecuteA(nullptr, "open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    (void)url;
    return false;
#endif
}

} // namespace bamboo::platform
