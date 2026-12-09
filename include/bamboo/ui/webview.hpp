#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace bamboo {

// An embedded page inside the host window, drawn by the system's own webview
// (WebKitGTK on Linux, the engine Discord's login page expects). BamboUI owns
// the plumbing; the app only says what to load and reads the messages the page
// posts back through `window.ipc.postMessage`.
namespace webview {

struct Options {
    std::string url{};
    // Runs at document start, before the page's own scripts (the login
    // hand-off: it watches Discord's login and posts the token back).
    std::string script{};
    // Logical px inside the host window.
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    // `window.ipc.postMessage(text)` from the page.
    std::function<void(std::string_view)> on_message{};
};

class View {
public:
    virtual ~View() = default;
    virtual void set_bounds(float x, float y, float width, float height) = 0;
    virtual void load(const std::string& url) = 0;
    virtual void close() = 0;
};

// Creates the platform view inside the given X11 window. Returns nullptr when
// the system has no webview toolkit (the app keeps running without it).
std::unique_ptr<View> create(const Options& options, unsigned long long x11_window,
                            void* x11_display);

// Drains the toolkit's pending events; call once per frame while a view lives.
void pump();

// Starts the toolkit (GTK on Linux). Runs before the window and the GPU stack
// on purpose: a webview created after them never paints a page.
void init();

// True when this build can create views at all.
bool available();

} // namespace webview
} // namespace bamboo
