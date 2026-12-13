#include "PtySession.hpp"

#if defined(_WIN32)

// Windows Phase 6 uses ConPTY; until then the backend compiles and reports a
// clean failure so the terminal view can show its error line.
namespace bamboo::terminal {

PtySession::~PtySession() = default;

bool PtySession::spawn(const std::string&, const std::string&, int, int, const std::string&,
                       const std::vector<std::pair<std::string, std::string>>&) {
    return false;
}
bool PtySession::read_available(std::string&) { return false; }
void PtySession::write(std::string_view) {}
void PtySession::flush_writes() {}
void PtySession::resize(int, int) {}
bool PtySession::poll_exit(int& status) { status = -1; return true; }
void PtySession::close() {}

} // namespace bamboo::terminal

#else

#include "PtySession.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>


namespace bamboo::terminal {

namespace {

void set_non_blocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int normalized_status(int raw) {
    if (WIFEXITED(raw)) return WEXITSTATUS(raw);
    if (WIFSIGNALED(raw)) return 128 + WTERMSIG(raw);
    return raw;
}

} // namespace

PtySession::~PtySession() { close(); }

bool PtySession::spawn(const std::string& shell, const std::string& cwd, int cols, int rows,
                       const std::string& command,
                       const std::vector<std::pair<std::string, std::string>>& env) {
    close();

    master_ = posix_openpt(O_RDWR | O_NOCTTY);
    if (master_ < 0) return false;
    // Never leak the master into the child: with it inherited, the shell keeps
    // the PTY alive (and survives the editor) after the app exits.
    fcntl(master_, F_SETFD, fcntl(master_, F_GETFD, 0) | FD_CLOEXEC);
    if (grantpt(master_) != 0 || unlockpt(master_) != 0) {
        close();
        return false;
    }
    const char* slave_name = ptsname(master_);
    if (!slave_name) {
        close();
        return false;
    }
    const std::string slave_path(slave_name);

    struct winsize ws {};
    ws.ws_col = static_cast<unsigned short>(cols > 0 ? cols : 80);
    ws.ws_row = static_cast<unsigned short>(rows > 0 ? rows : 24);

    const pid_t child_pid = fork();
    child_ = static_cast<long long>(child_pid);
    if (child_pid < 0) {
        close();
        return false;
    }
    if (child_pid == 0) {
        if (master_ >= 0) ::close(master_);
        // The host may have been started with SIGINT/SIGHUP ignored (a
        // background job in a shell). exec() preserves ignored dispositions,
        // so the shell would ignore Ctrl+C forever. Reset them here.
        for (const int sig : {SIGINT, SIGQUIT, SIGHUP, SIGPIPE, SIGTERM}) {
            signal(sig, SIG_DFL);
        }
        sigset_t empty_mask;
        sigemptyset(&empty_mask);
        sigprocmask(SIG_SETMASK, &empty_mask, nullptr);

        setsid();
        const int slave = ::open(slave_path.c_str(), O_RDWR);
        if (slave < 0) _exit(127);
        ioctl(slave, TIOCSCTTY, 0);
        dup2(slave, STDIN_FILENO);
        dup2(slave, STDOUT_FILENO);
        dup2(slave, STDERR_FILENO);
        if (slave > STDERR_FILENO) ::close(slave);
        ioctl(STDIN_FILENO, TIOCSWINSZ, &ws);

        const char* work_dir = cwd.empty() ? std::getenv("HOME") : cwd.c_str();
        if (work_dir && work_dir[0]) chdir(work_dir);

        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        for (const auto& [key, value] : env) {
            if (!key.empty()) setenv(key.c_str(), value.c_str(), 1);
        }

        const char* env_shell = std::getenv("SHELL");
        const std::string shell_path =
            !shell.empty() ? shell : (env_shell && env_shell[0] ? env_shell : "/bin/bash");
        const size_t slash = shell_path.find_last_of('/');
        const std::string argv0 =
            slash == std::string::npos ? shell_path : shell_path.substr(slash + 1);

        const std::string command_bytes = command;
        if (!command_bytes.empty()) {
            execl(shell_path.c_str(), argv0.c_str(), "-c", command_bytes.c_str(),
                  static_cast<char*>(nullptr));
        } else {
            execl(shell_path.c_str(), argv0.c_str(), static_cast<char*>(nullptr));
        }
        _exit(127);
    }

    ioctl(master_, TIOCSWINSZ, &ws);
    set_non_blocking(master_);
    signal(SIGPIPE, SIG_IGN);
    exited_ = false;
    status_ = 0;
    return true;
}

bool PtySession::read_available(std::string& out) {
    if (master_ < 0) return false;
    flush_writes();
    char buffer[65536];
    for (;;) {
        const ssize_t n = ::read(master_, buffer, sizeof(buffer));
        if (n > 0) {
            out.append(buffer, static_cast<size_t>(n));
            continue;
        }
        if (n == 0) return false;
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return true;
        return false;
    }
}

void PtySession::write(std::string_view data) {
    if (master_ < 0 || data.empty()) return;
    pending_write_.append(data);
    flush_writes();
}

void PtySession::flush_writes() {
    if (master_ < 0) {
        pending_write_.clear();
        return;
    }
    size_t offset = 0;
    while (offset < pending_write_.size()) {
        const ssize_t n = ::write(master_, pending_write_.data() + offset,
                                  pending_write_.size() - offset);
        if (n > 0) {
            offset += static_cast<size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        break; // EAGAIN: keep the rest for the next pump tick.
    }
    pending_write_.erase(0, offset);
}

void PtySession::resize(int cols, int rows) {
    if (master_ < 0) return;
    struct winsize ws {};
    ws.ws_col = static_cast<unsigned short>(cols > 0 ? cols : 1);
    ws.ws_row = static_cast<unsigned short>(rows > 0 ? rows : 1);
    ioctl(master_, TIOCSWINSZ, &ws);
}

bool PtySession::poll_exit(int& status) {
    if (child_ <= 0 || exited_) {
        status = status_;
        return exited_;
    }
    int child_status = 0;
    const pid_t result = waitpid(static_cast<pid_t>(child_), &child_status, WNOHANG);
    if (static_cast<long long>(result) == child_) {
        exited_ = true;
        status_ = normalized_status(child_status);
        status = status_;
        return true;
    }
    return false;
}

void PtySession::close() {
    if (master_ >= 0) {
        ::close(master_);
        master_ = -1;
    }
    if (child_ > 0) {
        int status = 0;
        if (waitpid(static_cast<pid_t>(child_), &status, WNOHANG) == 0) {
            // The child is a session leader: signal its process group first so
            // the whole job dies, then reap it.
            if (::kill(-static_cast<pid_t>(child_), SIGHUP) != 0) {
                ::kill(static_cast<pid_t>(child_), SIGHUP);
            }
            waitpid(static_cast<pid_t>(child_), &status, 0);
        }
        child_ = -1;
    }
    exited_ = false;
    status_ = 0;
    pending_write_.clear();
}

} // namespace bamboo::terminal
#endif
