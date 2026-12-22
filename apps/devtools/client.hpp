#pragma once
// Devtools-side reader. One worker thread owns the socket and parses the
// stream; the UI thread only borrows finished snapshots.

#include "devtools/protocol.hpp"

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace devtools_app {

namespace protocol = bamboo::devtools::protocol;

class Client {
public:
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client() = default;

    void connect(int port);
    void stop();

    [[nodiscard]] bool connected() const { return m_connected; }

    // Sends one command line to the app. Commands share the snapshot socket,
    // which is a stream in both directions.
    void send(std::string message);

    // Picker state as the app reports it, plus the local echo a click sets
    // before the app has had a chance to answer.
    [[nodiscard]] bool picking() const { return m_picking; }
    void set_picking(bool on) { m_picking = on; }
    [[nodiscard]] bool layout_overlay() const { return m_overlay; }
    void set_layout_overlay(bool on) { m_overlay = on; }

    // Copies the newest snapshot and drains pending log lines. Returns true
    // when something changed, so the view can keep a stable frame otherwise.
    bool poll(protocol::DevSnapshot& snapshot, std::vector<protocol::DevLog>& logs);

private:
    void run(int port);

    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_connected{false};
    std::atomic<int> m_fd{-1};
    std::atomic<bool> m_picking{false};
    std::atomic<bool> m_overlay{false};
    std::mutex m_send_mutex;

    std::mutex m_mutex;
    bool m_picking_seen = false;
    protocol::DevSnapshot m_snapshot{};
    uint64_t m_taken_seq = 0;
    std::vector<protocol::DevLog> m_logs{};
};

Client& client();

} // namespace devtools_app
