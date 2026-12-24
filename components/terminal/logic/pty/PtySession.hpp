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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::terminal {

// PTY backend: forkpty on POSIX and ConPTY (Windows 10 1809+) on Windows.
// The shell (or `shell -c command`) runs behind a non-blocking read side so
// the UI pump never waits on the child.
class PtySession {
public:
    PtySession() = default;
    ~PtySession();
    PtySession(const PtySession&) = delete;
    PtySession& operator=(const PtySession&) = delete;

    bool spawn(const std::string& shell, const std::string& cwd, int cols, int rows,
               const std::string& command = {},
               const std::vector<std::pair<std::string, std::string>>& env = {});
    // Appends everything available; returns false when the slave closed.
    bool read_available(std::string& out);
    void write(std::string_view data);
    // Retries a partial write left over from a full PTY buffer. The pump calls
    // it every tick so a paste is never silently truncated.
    void flush_writes();
    void resize(int cols, int rows);
    void close();
    // Normalized exit code (128 + signal when the child was killed).
    bool poll_exit(int& status);
    [[nodiscard]] bool is_open() const {
#if defined(_WIN32)
        return process_ != nullptr;
#else
        return master_ >= 0;
#endif
    }
    [[nodiscard]] long long pid() const { return child_; }

private:
    int master_ = -1;
    long long child_ = -1;
    bool exited_ = false;
    int status_ = 0;
    std::string pending_write_{};
#if defined(_WIN32)
    // Opaque Win32 handles: HPCON, process, ConPTY stdin write / stdout read.
    void* pseudo_console_ = nullptr;
    void* process_ = nullptr;
    void* input_ = nullptr;
    void* output_ = nullptr;
#endif
};

} // namespace bamboo::terminal