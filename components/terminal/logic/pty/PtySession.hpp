#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::terminal {

// POSIX PTY: opens a pseudo-terminal, forks the shell (or `shell -c command`)
// and keeps the master non-blocking. Ported from InnertaEngine's PtySession.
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
    [[nodiscard]] bool is_open() const { return master_ >= 0; }
    [[nodiscard]] long long pid() const { return child_; }

private:
    int master_ = -1;
    long long child_ = -1;
    bool exited_ = false;
    int status_ = 0;
    std::string pending_write_{};
};

} // namespace bamboo::terminal