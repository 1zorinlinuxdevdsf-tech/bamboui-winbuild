#pragma once
#include <bamboo/anim/anim.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/core/state.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/signal.hpp>
#include <bamboo/ui/theme.hpp>
#include <bamboo/ui/webview.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
#include <string>

namespace bamboo {

struct WindowOptions {
    std::string title = "BamboUI";
    int width = 900;
    int height = 600;
    // Mailbox present when the surface offers it: the encoder never stalls
    // behind the display queue, so scrolling stays at the GPU's pace with no
    // judder bunching. Frames are only presented on change, so an idle window
    // costs nothing either way. Set true for strict FIFO pacing.
    bool vsync = false;
    bool native_titlebar = true; // false = frameless window (custom titlebar)
    std::string font_path{};     // empty → bundled Inter, then system fallback
};

// Per-frame context handed to the root view and to every component.
class Ui {
public:
    virtual ~Ui() = default;

    virtual Theme& theme() = 0;
    // Every component is reached through here; the core does not name one.
    virtual ComponentRegistry& components() = 0;
    virtual float scale() const = 0;
    virtual float width() const = 0;
    virtual float height() const = 0;
    virtual void request_repaint() = 0;

    // Focuses the editable node whose edit key is `key` on the next frame (for
    // example the composer after it sends a message). Hosts without keyboard
    // editing may leave the no-op default.
    virtual void focus_edit(std::string /*key*/) {}

    // Focuses the focusable surface whose key() is key on the next frame
    // (see Element::focusable). For components that act as full apps.
    virtual void request_focus(std::string /*key*/) {}

    // True while the focusable surface named key holds keyboard focus.
    [[nodiscard]] virtual bool surface_focused(std::string_view /*key*/) const { return false; }

    // Selected text of the active editable node, or empty when there is no
    // selection. Views use it for actions on the selected word (context menus).
    [[nodiscard]] virtual std::string selected_text() const { return {}; }

    // ── Text clipboard ────────────────────────────────────────────────────
    // Context menus in editors and inputs call these; they are the same
    // actions as Ctrl+X / Ctrl+C / Ctrl+V, so the menu and the keyboard never
    // drift apart. can_* drives the enabled state of the menu rows.
    [[nodiscard]] virtual bool can_cut_text() const { return false; }
    [[nodiscard]] virtual bool can_copy_text() const { return false; }
    [[nodiscard]] virtual bool can_paste_text() const { return false; }
    virtual bool cut_text() { return false; }
    virtual bool copy_text() { return false; }
    virtual bool paste_text() { return false; }
    // Arbitrary text to the system clipboard (e.g. "Copy path" menu rows).
    virtual void set_clipboard_text(const std::string& /*text*/) {}

    // Native open-file dialog (GTK on Linux). `pattern` is a glob such as
    // "*.sef"; empty means no filter. Nullopt = cancelled/unavailable.
    virtual std::optional<std::string> pick_file(std::string_view /*filter_name*/,
                                                 std::string_view /*pattern*/) {
        return std::nullopt;
    }
    // Current system clipboard text (paste sources). Empty when unavailable.
    [[nodiscard]] virtual std::string get_clipboard_text() const { return {}; }

    // Runs `callback` on the UI thread after `seconds`. Hosts that do not need
    // timers may leave the no-op default; tooltips fall back to immediate show.
    virtual uint64_t schedule_after(float /*seconds*/, std::function<void()> /*callback*/) {
        return 0;
    }
    virtual void cancel_scheduled(uint64_t /*timer_id*/) {}

    // Builds a registered component as a window-space overlay above the root.
    // (x, y) is the top-left in logical pixels. One overlay is active at a time
    // and it is rebuilt with the rest of the frame.
    virtual void show_overlay(std::string component_id, const Props& props, float x,
                              float y) = 0;
    virtual void hide_overlay() = 0;

    // The native window the UI is drawn in (X11 on Linux), so an app can place
    // a webview of its own inside it. 0 when the host has no such handle.
    [[nodiscard]] virtual unsigned long long x11_window() const { return 0; }
    [[nodiscard]] virtual void* x11_display() const { return nullptr; }

    // An embedded page (the system webview) at a logical-pixel rect. False
    // when the host has no webview toolkit; the app keeps running without it.
    virtual bool show_webview(const webview::Options& /*options*/) { return false; }
    virtual void hide_webview() {}
    virtual void set_webview_bounds(float /*x*/, float /*y*/, float /*w*/, float /*h*/) {}

    // Window controls (available when the host is a desktop window).
    virtual void window_minimize() {}
    virtual void window_maximize() {}
    virtual void window_restore() {}
    virtual void window_close() {}
    virtual void window_start_drag() {}
    [[nodiscard]] virtual bool window_is_maximized() const { return false; }
    [[nodiscard]] virtual bool window_native_titlebar() const { return true; }

    // Values the window owns instead of the view. A view that keeps its state
    // here keeps it across a hot reload, and every write repaints on its own.
    State& state() { return m_state; }

    // Persisted splitter ratios (key -> ratio).
    [[nodiscard]] virtual std::map<std::string, float, std::less<>> get_splits() const { return {}; }
    virtual void set_splits(const std::map<std::string, float, std::less<>>& ) {}

    // Current vertical scroll offset for a scroll container keyed by `key`.
    // Views use it to virtualize long lists (render only the visible window).
    virtual float scroll_offset(std::string_view key) { return 0.0f; }
    virtual float scroll_offset_x(std::string_view key) { return 0.0f; }
    // Sets a scroll viewport's offset + smooth-scroll target (reveal).
    virtual void set_scroll_offset(std::string_view /*key*/, float /*y*/) {}

    // The animation runtime. A window opened through App gets a live one; a
    // headless build leaves it inert, so components land on their final values
    // and tests stay deterministic.
    Anim& anim() { return m_anim; }
    [[nodiscard]] const Anim& anim() const { return m_anim; }

private:
    State m_state{};
    Anim m_anim{};
};

class App {
public:
    // Blocks until the window closes. Returns the process exit code.
    static int run(const WindowOptions& options, std::function<Element(Ui&)> build);

    // Same, with the theme the app runs with. A reloadable build may override
    // both after a swap, so an edit to the title, the size or a token in the
    // app's own source is applied to the window that is already open.
    static int run(const WindowOptions& options, const Theme& theme,
                   std::function<Element(Ui&)> build);
};

} // namespace bamboo
