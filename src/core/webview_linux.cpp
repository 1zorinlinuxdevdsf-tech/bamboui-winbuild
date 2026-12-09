// The embedded web pages: WebKitGTK in a GTK window reparented into BamboUI's
// own X11 window. Discord's login page (and the captchas it shows) expect a
// real browser engine; the system's webview is the one installed here.

#include <bamboo/ui/webview.hpp>

#if defined(BAMBOO_HAVE_WEBKIT) && defined(__linux__)

#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

#include <gdk/gdkx.h>
#include <X11/Xlib.h>

#include <algorithm>
#include <cstdlib>
#include <string>

namespace bamboo::webview {

namespace {

struct GtkState {
    bool ready = false;
};

GtkState& gtk_state() {
    static GtkState state;
    return state;
}

bool ensure_gtk() {
    GtkState& state = gtk_state();
    if (state.ready) return true;
    // Same workarounds RustCord's linux.rs sets before GTK starts: WebKitGTK's
    // DMA-BUF renderer fails inside a foreign X11 window on some GPUs
    // (NVIDIA/XWayland: GLXBadWindow), and a value the user set is kept.
    if (!std::getenv("WEBKIT_DISABLE_DMABUF_RENDERER")) {
        setenv("WEBKIT_DISABLE_DMABUF_RENDERER", "1", 0);
    }
    if (!gtk_init_check(nullptr, nullptr)) return false;
    state.ready = true;
    return true;
}

class LinuxView final : public View {
public:
    LinuxView(const Options& options, unsigned long long x11_window, void* x11_display)
        : m_display(static_cast<Display*>(x11_display)),
          m_parent(static_cast<Window>(x11_window)),
          m_on_message(options.on_message) {
        m_context = webkit_web_context_new_ephemeral();
        m_web = webkit_web_view_new_with_context(m_context);
        // The view owns its content manager; keep our own reference so the
        // handler can be unregistered when the view closes.
        m_manager = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(m_web));
        g_object_ref(m_manager);

        webkit_user_content_manager_register_script_message_handler(m_manager, "bamboo");
        g_signal_connect(m_manager, "script-message-received::bamboo",
                         G_CALLBACK(&LinuxView::on_script_message), this);

        // Discord's page posts through window.ipc.postMessage (the same call
        // RustCord's hand-off script uses); WebKitGTK names the bridge
        // webkit.messageHandlers.
        std::string shim =
            "window.ipc = window.ipc || {postMessage: function (m) { try { "
            "window.webkit.messageHandlers.bamboo.postMessage(String(m)); } catch (e) {} }};";
        if (!options.script.empty()) shim += "\n" + options.script;
        WebKitUserScript* script = webkit_user_script_new(
            shim.c_str(), WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
            WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, nullptr, nullptr);
        webkit_user_content_manager_add_script(m_manager, script);
        webkit_user_script_unref(script);

        WebKitSettings* settings = webkit_web_view_get_settings(WEBKIT_WEB_VIEW(m_web));
        webkit_settings_set_enable_developer_extras(settings, TRUE);
        webkit_settings_set_javascript_can_open_windows_automatically(settings, FALSE);
        webkit_settings_set_enable_media(settings, TRUE);
        // The login page's captcha and passkeys work without these; keeping
        // them on avoids the page thinking it is in a stripped browser.
        webkit_settings_set_enable_webaudio(settings, TRUE);
        // The page is embedded in a foreign window (a Vulkan surface): the
        // accelerated compositing path draws nothing there, so render in
        // software. The login page (and its captcha) needs no GPU.
        webkit_settings_set_hardware_acceleration_policy(
            settings, WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER);

        g_signal_connect(m_web, "load-changed",
                         G_CALLBACK(&LinuxView::on_load_changed), this);
        g_signal_connect(m_web, "load-failed", G_CALLBACK(&LinuxView::on_load_failed), this);
        g_signal_connect(m_web, "web-process-terminated",
                         G_CALLBACK(&LinuxView::on_web_process_terminated), this);
        g_timeout_add_seconds(2, &LinuxView::log_progress, this);
        if (const char* shot = std::getenv("BAMBOO_WEBVIEW_SNAPSHOT")) {
            m_snapshot_path = shot;
            g_timeout_add_seconds(8, &LinuxView::take_snapshot, this);
        }

        // The host window as a GdkWindow, so the page can be given its visual.
        // A GTK window takes GDK's RGBA visual by default (0x197 against the
        // host's 0x21); reparenting a different visual into the host is what
        // left the page painting nothing but its background.
        const bool float_mode = std::getenv("BAMBOO_WEBVIEW_FLOAT") != nullptr;
        if (!float_mode) {
            gdk_display_sync(gdk_display_get_default());
            m_foreign =
                gdk_x11_window_foreign_new_for_display(gdk_display_get_default(), m_parent);
        }

        // An undecorated toplevel moved into the host window: exactly what the
        // standalone embedding test does (a popup was never painted there).
        m_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_decorated(GTK_WINDOW(m_window), FALSE);
        gtk_window_set_resizable(GTK_WINDOW(m_window), FALSE);
        gtk_window_set_default_size(GTK_WINDOW(m_window), int(options.width),
                                    int(options.height));
        if (m_foreign) {
            if (GdkVisual* visual = gdk_window_get_visual(m_foreign)) {
                gtk_widget_set_visual(m_window, visual);
            }
        }
        gtk_container_add(GTK_CONTAINER(m_window), m_web);
        gtk_widget_show_all(m_window);
        gtk_widget_realize(m_window);

        GdkWindow* own = gtk_widget_get_window(m_window);
        if (own && m_display && m_parent && !float_mode) {
            const Window xid = GDK_WINDOW_XID(own);
            XReparentWindow(m_display, xid, m_parent, int(options.x), int(options.y));
            XMoveResizeWindow(m_display, xid, int(options.x), int(options.y),
                              std::max(1, int(options.width)),
                              std::max(1, int(options.height)));
            XMapWindow(m_display, xid);
            XFlush(m_display);
        }
        m_gdk = own;

        if (!options.url.empty()) webkit_web_view_load_uri(WEBKIT_WEB_VIEW(m_web), options.url.c_str());
    }

    ~LinuxView() override { close(); }

    void set_bounds(float x, float y, float width, float height) override {
        if (!m_gdk) return;
        // Only on a real change: the app calls this every frame, and a
        // configure per frame restarted the page's paint before it finished
        // (the view stayed white).
        if (m_bounds_set && m_x == int(x) && m_y == int(y) &&
            m_w == std::max(1, int(width)) && m_h == std::max(1, int(height))) {
            return;
        }
        m_bounds_set = true;
        m_x = int(x);
        m_y = int(y);
        m_w = std::max(1, int(width));
        m_h = std::max(1, int(height));
        gdk_window_move_resize(m_gdk, m_x, m_y, m_w, m_h);
    }

    void load(const std::string& url) override {
        if (m_web) webkit_web_view_load_uri(WEBKIT_WEB_VIEW(m_web), url.c_str());
    }

    void close() override {
        if (m_window) {
            gtk_widget_destroy(m_window);
            m_window = nullptr;
            m_web = nullptr;
        }
        if (m_manager) {
            g_object_unref(m_manager);
            m_manager = nullptr;
        }
        if (m_context) {
            g_object_unref(m_context);
            m_context = nullptr;
        }
    }

private:
    static void on_load_changed(WebKitWebView* view, WebKitLoadEvent event, gpointer user_data) {
        (void)user_data;
        const char* uri = webkit_web_view_get_uri(view);
        g_message("webview: load event %d for %s", int(event), uri ? uri : "?");
        if (event != WEBKIT_LOAD_FINISHED) return;
        const char* title = webkit_web_view_get_title(view);
        g_message("webview: loaded %s (%s)", uri ? uri : "?", title ? title : "");
    }

    // Diagnostic (BAMBOO_WEBVIEW_SNAPSHOT=path.png): the page's own pixels,
    // independent of what the window system shows. Tells "the page didn't
    // paint" from "the page painted but never reached the screen".
    static void on_snapshot_ready(GObject* source, GAsyncResult* result, gpointer data) {
        auto* path = static_cast<std::string*>(data);
        GError* error = nullptr;
        cairo_surface_t* surface = webkit_web_view_get_snapshot_finish(
            WEBKIT_WEB_VIEW(source), result, &error);
        if (!surface) {
            g_message("webview: snapshot failed: %s", error ? error->message : "?");
            if (error) g_error_free(error);
            delete path;
            return;
        }
        if (cairo_surface_write_to_png(surface, path->c_str()) == CAIRO_STATUS_SUCCESS) {
            g_message("webview: snapshot %dx%d written to %s",
                      cairo_image_surface_get_width(surface),
                      cairo_image_surface_get_height(surface), path->c_str());
        } else {
            g_message("webview: snapshot could not be written to %s", path->c_str());
        }
        cairo_surface_destroy(surface);
        delete path;
    }

    static gboolean take_snapshot(gpointer data) {
        auto* self = static_cast<LinuxView*>(data);
        if (!self->m_web) return G_SOURCE_REMOVE;
        // The full document ignores whether the widget is visible on screen:
        // if this one has the page's pixels, the page renders and only the
        // window/visibility path is wrong.
        auto* path = new std::string(self->m_snapshot_path + ".full.png");
        webkit_web_view_get_snapshot(WEBKIT_WEB_VIEW(self->m_web),
                                     WEBKIT_SNAPSHOT_REGION_FULL_DOCUMENT,
                                     WEBKIT_SNAPSHOT_OPTIONS_NONE, nullptr,
                                     &LinuxView::on_snapshot_ready, path);
        return G_SOURCE_REMOVE;
    }

    static gboolean log_progress(gpointer data) {
        auto* self = static_cast<LinuxView*>(data);
        if (!self->m_web) return G_SOURCE_REMOVE;
        auto* view = WEBKIT_WEB_VIEW(self->m_web);
        g_message("webview: progress %.2f alloc %dx%d win %dx%d mapped %d/%d realized %d uri %s",
                  webkit_web_view_get_estimated_load_progress(view),
                  gtk_widget_get_allocated_width(self->m_web),
                  gtk_widget_get_allocated_height(self->m_web),
                  gtk_widget_get_allocated_width(self->m_window),
                  gtk_widget_get_allocated_height(self->m_window),
                  gtk_widget_get_mapped(self->m_web) ? 1 : 0,
                  gtk_widget_get_mapped(self->m_window) ? 1 : 0,
                  gtk_widget_get_realized(self->m_web) ? 1 : 0,
                  webkit_web_view_get_uri(view) ? webkit_web_view_get_uri(view) : "?");
        return G_SOURCE_CONTINUE;
    }

    static void on_web_process_terminated(WebKitWebView*, WebKitWebProcessTerminationReason reason,
                                          gpointer) {
        g_message("webview: web process terminated (%d)", int(reason));
    }

    static gboolean on_load_failed(WebKitWebView*, WebKitLoadEvent, const gchar* uri,
                                   GError* error, gpointer) {
        g_message("webview: failed %s: %s", uri ? uri : "?", error ? error->message : "?");
        return FALSE;
    }

    static void on_script_message(WebKitUserContentManager*, WebKitJavascriptResult* result,
                                  gpointer user_data) {
        auto* self = static_cast<LinuxView*>(user_data);
        if (!self->m_on_message) return;
        JSCValue* value = webkit_javascript_result_get_js_value(result);
        if (!value || !jsc_value_is_string(value)) return;
        char* text = jsc_value_to_string(value);
        if (text) {
            self->m_on_message(std::string_view(text));
            g_free(text);
        }
    }

    Display* m_display = nullptr;
    Window m_parent = 0;
    GdkWindow* m_gdk = nullptr;
    GdkWindow* m_foreign = nullptr;
    bool m_bounds_set = false;
    int m_x = 0, m_y = 0, m_w = 0, m_h = 0;
    std::string m_snapshot_path{};
    GtkWidget* m_window = nullptr;
    GtkWidget* m_web = nullptr;
    WebKitWebContext* m_context = nullptr;
    WebKitUserContentManager* m_manager = nullptr;
    std::function<void(std::string_view)> m_on_message;
};

} // namespace

bool available() { return true; }

void init() { ensure_gtk(); }

std::unique_ptr<View> create(const Options& options, unsigned long long x11_window,
                            void* x11_display) {
    if (!ensure_gtk()) return nullptr;
    return std::make_unique<LinuxView>(options, x11_window, x11_display);
}

void pump() {
    if (!gtk_state().ready) return;
    while (gtk_events_pending()) gtk_main_iteration_do(false);
}

} // namespace bamboo::webview

#else

namespace bamboo::webview {

bool available() { return false; }
std::unique_ptr<View> create(const Options&, unsigned long long, void*) { return nullptr; }
void pump() {}
void init() {}

} // namespace bamboo::webview

#endif
