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

// Relay — a local shell with saved commands.
// Graphite instrument panels, ice-blue signal, mono readouts. Real POSIX PTY
// terminal, editable command deck, confirmation modal, and a runbook list.

#include "ui_kit.hpp"

#include <bamboo/components/code_editor/CodeEditorApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>
#include <bamboo/components/terminal/TerminalApi.hpp>
#include <bamboo/components/terminal/TerminalSession.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const char* kConfirmOpen = "rl_confirm_open";

const Color kBg = rgb(0x0B0F14);
const Color kPanel = rgb(0x10161E);
const Color kRaised = rgb(0x16202B);
const Color kWell = rgb(0x070A0E);
const Color kInk = rgb(0xE8EEF5);
const Color kMuted = rgb(0x8A98A8);
const Color kRule = rgb(0x222D3B);
const Color kRule2 = rgb(0x334356);
const Color kBlue = rgb(0x6DB8FF);
const Color kIce = rgb(0x9ED8F5);
const Color kWarm = rgb(0xE3B36B);

struct Runbook {
    const char* id;
    const char* name;
    const char* kind;
    const char* command;
    const char* note;
};

const Runbook kRunbooks[] = {
    {"inspect", "Inspect the workspace", "filesystem", "pwd && ls -la",
     "Lists the current directory and its contents. Edit the command before running if you want a longer listing."},
    {"disk", "Disk usage", "storage", "df -h .",
     "Shows the mounted volume and the free space left for the workspace."},
    {"ports", "Listening ports", "network", "ss -ltn 2>/dev/null || netstat -ltn 2>/dev/null",
     "Prints TCP sockets in listen state. `ss` is preferred when it is installed."},
    {"git", "Repository status", "version control",
     "git status --short --branch 2>/dev/null || echo \"No repository in this workspace\"",
     "Short branch and working tree status. Initialize a repository here to track changes."},
    {"env", "Shell environment", "runtime", "printf '%s\\n' \"$SHELL\" \"$PWD\" \"$USER\"",
     "Prints the active shell, working directory and user, one per line."},
};
constexpr int kRunbookCount = int(sizeof(kRunbooks) / sizeof(kRunbooks[0]));

Theme theme() {
    Theme t = Theme::dark();
    t.bg = kBg;
    t.surface = kPanel;
    t.surface_alt = kRaised;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kBlue;
    t.primary_fg = rgb(0x06111B);
    t.danger = rgb(0xF07A68);
    t.success = kBlue;
    t.shadow_color = rgba(0x000000, 170);
    t.radius_xs = 3.0f;
    t.radius_sm = 5.0f;
    t.radius_md = 8.0f;
    t.radius_lg = 10.0f;
    t.radius_xl = 14.0f;
    t.radius_panel = 8.0f;
    t.radius_input = 6.0f;
    t.font_size = 14.0f;
    // A terminal palette without green: amber replaces the green slots.
    t.terminal_ansi = {
        rgb(0x0B0F14), rgb(0xE06C5B), rgb(0xE3B36B), rgb(0xD6A85A),
        rgb(0x6DB8FF), rgb(0xC099F2), rgb(0x7DD3E8), rgb(0xD7E0EA),
        rgb(0x4A5666), rgb(0xF29A8C), rgb(0xF0C27B), rgb(0xEAC07A),
        rgb(0x9ED8F5), rgb(0xD8BEFA), rgb(0xA8E4F2), rgb(0xF3F7FB),
    };
    t.syntax_keyword = rgb(0xC099F2);
    t.syntax_string = rgb(0xE3B36B);
    t.syntax_comment = rgb(0x667586);
    t.syntax_function = rgb(0x6DB8FF);
    t.syntax_type = rgb(0x7DD3E8);
    t.syntax_number = rgb(0xF0A25C);
    return t;
}

std::string ensure_workspace() {
    static const std::string dir = [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path root = fs::temp_directory_path(ec) / "relay-workspace";
        fs::create_directories(root / "notes", ec);
        fs::create_directories(root / "scripts", ec);
        auto put = [&](const fs::path& file, const char* text) {
            if (fs::exists(file, ec)) return;
            std::ofstream out(file);
            if (out) out << text;
        };
        put(root / "README.md",
            "# Operations workspace\n\nRunbooks and notes for the weekly maintenance window.\n");
        put(root / "services.txt",
            "api        running\nworker     running\nscheduler  idle\n");
        put(root / "notes" / "maintenance.md",
            "# Maintenance window\n\n- Rotate logs\n- Check disk usage\n- Verify backups\n");
        put(root / "scripts" / "backup.sh",
            "#!/bin/sh\nset -eu\necho \"Snapshot started\"\n");
        return root.string();
    }();
    return dir;
}

std::shared_ptr<terminal::Session>& shell() {
    static std::shared_ptr<terminal::Session> session;
    if (!session) {
        terminal::SessionOptions options;
        options.shell = "";
        options.cwd = ensure_workspace();
        options.scrollback = 4000;
        session = terminal::Session::spawn(options);
    }
    return session;
}

std::string default_command(int idx) {
    return kRunbooks[std::clamp(idx, 0, kRunbookCount - 1)].command;
}

std::string command_for(Ui& ui, int idx) {
    return ui.state().get_string("rl_cmd_" + std::to_string(idx), default_command(idx));
}

void run_command(Ui& ui, int idx) {
    const std::string cmd = command_for(ui, idx);
    if (auto s = shell()) s->write(cmd + "\r");
    ui.state().set_string("rl_last", "Ran " + std::string(kRunbooks[idx].name));
    ui.request_repaint();
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.35f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

Element primary_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 36.0).set("padding_x", 16.0).set("radius", 6.0)
        .set("size", 12.5).set("weight", "semibold").set("border", false)
        .set("background", "#6DB8FF").set("text_color", "#06111B");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 34.0).set("padding_x", 14.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "medium").set("border", true)
        .set("border_width", 1.0).set("border_color", "#334356")
        .set("background", "transparent").set("text_color", "#E8EEF5")
        .set("hover_background", "#16202B");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.ctrl() && e.key == GLFW_KEY_ENTER) {
            const int sel = host->state().get_int("rl_sel", 0);
            if (host->state().get_bool("rl_confirm", false)) {
                overlay::show(*host, kConfirmOpen);
            } else {
                run_command(*host, sel);
            }
            return {true, true};
        }
        if (e.ctrl() && e.key == GLFW_KEY_F) {
            host->focus_edit("rl_search");
            return {true, true};
        }
        if (e.key == GLFW_KEY_ESCAPE) {
            if (host->state().get_bool("rl_ctx_open", false)) {
                host->state().set_bool("rl_ctx_open", false);
                return {true, false};
            }
            if (overlay::open(*host, kConfirmOpen)) {
                overlay::hide(*host, kConfirmOpen);
                return {true, false};
            }
        }
        return {};
    });
}

Element build_confirm_overlay(Ui& ui, int idx) {
    overlay::OverlayProps scrim;
    scrim.state_key = kConfirmOpen;
    scrim.opacity = 0.56f;
    scrim.background = "#05080C";
    Element modal = overlay::build(scrim);

    Element panel = div().flex_col().gap(12.0f).w(px(480.0f)).p(20.0f)
                        .rounded(9.0f).bg(kPanel).border(1.0f, kRule2);
    panel.child(ui::label("Run this command?", 17.0f, kInk, FontWeight::SemiBold));
    panel.child(ui::label(std::string("It will be sent to the active shell as ") +
                              kRunbooks[idx].name + ".",
                          12.0f, kMuted, FontWeight::Regular, 1.45f));
    Element code = div().p(12.0f).rounded(6.0f).bg(kWell).border(1.0f, kRule).w(pct(100.0f));
    Element cmd = mono(command_for(ui, idx), 12.0f, kIce);
    cmd.text_selectable(true);
    code.child(cmd);
    panel.child(code);
    Element actions = div().flex().items_center().justify_end().gap(8.0f).w(pct(100.0f));
    actions.child(outline_btn(ui, "Cancel", [&ui] { overlay::hide(ui, kConfirmOpen); }));
    actions.child(primary_btn(ui, "Run command", [&ui, idx] {
        overlay::hide(ui, kConfirmOpen);
        run_command(ui, idx);
    }));
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kConfirmOpen);
    modal.child(panel);
    return modal;
}

Element build_runbook_menu(Ui& ui) {
    const int idx = std::clamp(ui.state().get_int("rl_ctx_idx", 0), 0, kRunbookCount - 1);
    menu::ContextMenuProps props;
    props.width = 214.0f;
    props.padding = 4.0f;
    props.gap = 2.0f;
    props.radius = 7.0f;
    props.background = "#10161E";
    props.border_color = "#334356";
    props.item_height = 31.0f;
    props.item_padding = 9.0f;
    props.item_radius = 5.0f;
    props.item_text_size = 12.5f;
    props.item_hover_background = "#1B2836";
    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("rl_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    add("Run in shell", [&ui, idx] { run_command(ui, idx); });
    add("Copy command", [&ui, idx] { ui.set_clipboard_text(command_for(ui, idx)); });
    add("Reset command", [&ui, idx] {
        const std::string name = "relay_cmd_" + std::to_string(idx);
        ui.state().set_string("rl_cmd_" + std::to_string(idx), default_command(idx));
        code_editor::set_editor_text(ui, name, default_command(idx));
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("rl_ctx_x", 280.0f))
        .top(ui.state().get_float("rl_ctx_y", 200.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("rl_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const int selected = std::clamp(ui.state().get_int("rl_sel", 0), 0, kRunbookCount - 1);
    const std::string search = ui.state().get_string("rl_search", "");
    const bool confirm = ui.state().get_bool("rl_confirm", false);
    const std::string last = ui.state().get_string("rl_last", "Idle");

    Element root = div().flex_col().size_full().bg(kBg).font_family("Inter");

    // ── Title bar ───────────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(10.0f).h(px(52.0f)).px(16.0f)
                      .w(pct(100.0f)).bg(kPanel);
    top.child(ui::icon_el(pi::terminal, 16.0f, "primary"));
    top.child(ui::label("Relay", 16.0f, kInk, FontWeight::SemiBold));
    top.child(div().w(px(1.0f)).h(px(16.0f)).bg(kRule2));
    top.child(mono("local shell", 11.0f, kMuted));
    top.child(spacer());
    top.child(mono(last, 11.0f, kMuted));
    const bool alive = shell() && shell()->alive();
    Element state = div().flex().items_center().gap(6.0f).px(9.0f).py(4.0f)
                        .rounded(4.0f).bg(kRaised);
    state.child(div().size(px(6.0f), px(6.0f)).rounded_full().bg(alive ? kBlue : kMuted));
    state.child(mono(alive ? "shell attached" : "shell exited", 10.5f, alive ? kIce : kMuted));
    top.child(state);
    root.child(top);
    root.child(ui::rule(kRule));

    Element body = div().flex().grow(1.0f).basis(px(0.0f)).w(pct(100.0f)).min_h(px(0.0f));

    // ── Runbooks sidebar ────────────────────────────────────────────────────
    Element side = div().flex_col().gap(10.0f).w(px(252.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(14.0f).bg(kPanel);
    side.child(mono("RUNBOOKS", 10.0f, kMuted, FontWeight::Medium));
    Element search_el = ui.components().create(
        "input", ui,
        Props{}.set("name", "rl_search").set("value", search)
            .set("placeholder", "Filter commands").set("height", 32.0)
            .set("size", 12.0).set("padding_x", 9.0).set("radius", 6.0)
            .set("background", "#0B0F14").set("border_color", "#222D3B")
            .set("text_color", "#E8EEF5"));
    search_el.on_text_change([&ui](const std::string& v) { ui.state().set_string("rl_search", v); });
    side.child(search_el);
    std::string q = search;
    std::transform(q.begin(), q.end(), q.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    Element list = div().flex_col().gap(3.0f).grow(1.0f).basis(px(0.0f))
                       .min_h(px(0.0f)).scroll_enabled(true).scroll_key("rl_list");
    for (int i = 0; i < kRunbookCount; ++i) {
        const Runbook& rb = kRunbooks[i];
        std::string hay = std::string(rb.name) + " " + rb.kind + " " + rb.command;
        std::transform(hay.begin(), hay.end(), hay.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (!q.empty() && hay.find(q) == std::string::npos) continue;
        const bool sel = i == selected;
        Element row = div().flex_col().gap(3.0f).w(pct(100.0f)).p(10.0f).rounded(6.0f)
                          .bg(sel ? kRaised : colors::transparent).cursor(Cursor::Hand);
        if (sel) row.border(1.0f, kRule2);
        row.child(mono(rb.name, 12.0f, sel ? kInk : kInk, FontWeight::Medium));
        Element kind = mono(rb.kind, 10.0f, sel ? kBlue : kMuted);
        row.child(kind);
        Style hover = row.style();
        if (!sel) hover.bg = with_alpha(kRaised, 0.55f);
        row.hover_style(hover);
        row.on_click([&ui, i] { ui.state().set_int("rl_sel", i); });
        row.on_right_click([&ui, i](float, float) {
            const PointerPosition pos = ui.pointer_position();
            ui.state().set_int("rl_ctx_idx", i);
            ui.state().set_float("rl_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 236.0f)));
            ui.state().set_float("rl_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 150.0f)));
            ui.state().set_bool("rl_ctx_open", true);
        });
        list.child(row);
    }
    side.child(list);
    side.child(ui::rule(kRule));
    Element keys = div().flex().items_center().gap(6.0f).w(pct(100.0f));
    Element kc = div().px(5.0f).py(2.0f).rounded(4.0f).bg(kRaised).border(1.0f, kRule);
    kc.child(mono("Ctrl+Enter", 9.5f, kMuted));
    keys.child(kc);
    keys.child(ui::label("run selected", 10.5f, kMuted));
    side.child(keys);
    body.child(side);

    // ── Terminal column ─────────────────────────────────────────────────────
    Element main = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(14.0f).bg(kBg);
    Element main_head = div().flex().items_center().gap(8.0f).w(pct(100.0f)).pb(8.0f);
    main_head.child(mono("terminal", 11.5f, kInk, FontWeight::Medium));
    main_head.child(mono("/bin/sh", 10.5f, kMuted));
    main_head.child(spacer());
    main_head.child(mono("80 x 24", 10.0f, kMuted));
    main.child(main_head);
    Element term_host = div().grow(1.0f).basis(px(0.0f)).min_h(px(0.0f)).w(pct(100.0f))
                            .rounded(8.0f).clip().bg(kWell).border(1.0f, kRule);
    terminal::Props tp;
    tp.name = "relay_shell";
    tp.session = shell();
    tp.font_family = "JetBrains Mono";
    tp.font_size = 12.5f;
    tp.line_height = 1.35f;
    tp.padding = 12.0f;
    tp.radius = 8.0f;
    tp.scrollback = 4000;
    tp.cursor = terminal::CursorStyle::Bar;
    tp.palette_from_theme = true;
    term_host.child(terminal::build(ui, tp));
    main.child(term_host);
    body.child(main);

    // ── Command deck ────────────────────────────────────────────────────────
    Element deck = div().flex_col().gap(10.0f).w(px(314.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(14.0f).bg(kPanel).scroll_enabled(true).scroll_key("rl_deck");
    const Runbook& rb = kRunbooks[selected];
    Element deck_head = div().flex().items_start().gap(8.0f).w(pct(100.0f));
    Element deck_title = div().flex_col().gap(3.0f).grow(1.0f).basis(px(0.0f));
    deck_title.child(ui::label(rb.name, 17.0f, kInk, FontWeight::SemiBold, 1.22f));
    deck_title.child(mono(std::string("runbook / ") + rb.kind, 10.0f, kMuted));
    deck_head.child(deck_title);
    deck.child(deck_head);

    Element deck_actions = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    deck_actions.child(primary_btn(ui, "Run in shell", [&ui, selected, confirm] {
        if (confirm) overlay::show(ui, kConfirmOpen);
        else run_command(ui, selected);
    }));
    deck_actions.child(outline_btn(ui, "Copy", [&ui, selected] {
        ui.set_clipboard_text(command_for(ui, selected));
        ui.state().set_string("rl_last", "Copied " + std::string(kRunbooks[selected].name));
    }));
    deck.child(deck_actions);

    deck.child(ui::rule(kRule));
    deck.child(mono("COMMAND", 10.0f, kMuted, FontWeight::Medium));
    Element editor_host = div().w(pct(100.0f)).h(px(168.0f)).rounded(7.0f).clip()
                              .border(1.0f, kRule).bg(kWell);
    code_editor::CodeEditorProps ep;
    ep.name = "relay_cmd_" + std::to_string(selected);
    ep.value = command_for(ui, selected);
    ep.size = 12.0f;
    ep.syntax = "none";
    ep.font_family = "JetBrains Mono";
    ep.radius = 0.0f;
    ep.auto_pair = false;
    ep.selection_bezier = false;
    code_editor::MinimapOptions mm;
    mm.enabled = false;
    ep.minimap = mm;
    ScrollOptions so;
    so.enabled = true;
    so.axis = ScrollAxis::Both;
    so.reserve_space = false;
    ep.scroll = so;
    ep.on_change = [&ui, selected](const std::string& text) {
        ui.state().set_string("rl_cmd_" + std::to_string(selected), text);
    };
    editor_host.child(code_editor::build(ui, ep));
    deck.child(editor_host);

    Element confirm_row = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    toggle::SwitchProps cs;
    cs.checked = confirm;
    cs.track_color = "#1B2633";
    cs.track_on_color = "#6DB8FF";
    cs.border_width = 1.0f;
    cs.border_color = "#334356";
    cs.thumb_color = "#E8EEF5";
    cs.thumb_on_color = "#06111B";
    cs.on_change = [&ui](bool v) { ui.state().set_bool("rl_confirm", v); };
    confirm_row.child(toggle::build(cs, ui));
    confirm_row.child(ui::label("Confirm before running", 12.0f, kInk));
    deck.child(confirm_row);

    deck.child(ui::rule(kRule));
    markdown::ViewProps mp;
    mp.source = rb.note;
    mp.key = "rl_note";
    mp.copy_button = false;
    mp.typography.size = 12.0f;
    mp.typography.line_height = 1.5f;
    mp.typography.block_gap = 6.0f;
    mp.typography.text = rgb(0xC3CFDC);
    mp.typography.muted = kMuted;
    mp.typography.link = kBlue;
    mp.typography.code_bg = kWell;
    mp.typography.code_family = "JetBrains Mono";
    Element note = markdown::view(ui, mp);
    deck.child(note);
    deck.child(ui::rule(kRule));
    deck.child(mono("SESSION", 9.5f, kMuted, FontWeight::Medium));
    auto session_row = [&](const char* k, const std::string& v) {
        Element r = div().flex().items_center().w(pct(100.0f));
        r.child(mono(k, 10.5f, kMuted));
        r.child(spacer());
        r.child(mono(v, 10.5f, kInk));
        return r;
    };
    deck.child(session_row("shell", "/bin/sh"));
    deck.child(session_row("terminal", "80 x 24"));
    deck.child(session_row("workdir", "relay-workspace"));
    deck.child(session_row("runbooks", std::to_string(kRunbookCount) + " saved"));
    deck.child(session_row("last action", last));
    body.child(deck);
    root.child(body);

    // Bottom status strip.
    root.child(ui::rule(kRule));
    Element status = div().flex().items_center().gap(10.0f).h(px(26.0f)).px(16.0f)
                         .w(pct(100.0f)).bg(kPanel);
    status.child(mono("POSIX PTY / libvterm", 9.5f, kMuted));
    status.child(spacer());
    status.child(mono("Right-click a runbook for actions", 9.5f, kMuted));
    root.child(status);

    if (ui.state().get_bool("rl_ctx_open", false)) root.child(build_runbook_menu(ui));
    if (overlay::open(ui, kConfirmOpen)) root.child(build_confirm_overlay(ui, selected));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Relay";
    options.width = 1400;
    options.height = 860;
    options.size_limits.min_width = 1080;
    options.size_limits.min_height = 640;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Bold.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Italic.ttf",
        "/usr/share/fonts/truetype/crosextra/Carlito-Regular.ttf",
        "/usr/share/fonts/truetype/crosextra/Carlito-Bold.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}