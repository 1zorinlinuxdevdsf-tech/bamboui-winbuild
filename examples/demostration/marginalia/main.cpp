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

// Marginalia — a reading and writing desk.
// Parchment paper, umber ink, one indigo signal, serif prose. Notes live in a
// quiet index; the open note is edited block by block through Markdown; the
// outline, tags and note stats sit in a resizable panel.

#include "ui_kit.hpp"

#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/resize/ResizeApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const char* kDeleteOpen = "mg_del_open";

const Color kPaper = rgb(0xFAF7F0);
const Color kPanel = rgb(0xF1ECE1);
const Color kCard = rgb(0xFFFDF8);
const Color kInk = rgb(0x2B241D);
const Color kMuted = rgb(0x7D7162);
const Color kRule = rgb(0xDFD5C4);
const Color kRule2 = rgb(0xC8BCA8);
const Color kIndigo = rgb(0x34327A);
const Color kIndigoSoft = rgb(0xE6E5F3);

struct Note {
    int id;
    std::string title;
    std::string tag;
    std::string date;
    std::string content;
};

std::vector<Note>& notes() {
    static std::vector<Note> list = {
        {1, "On keeping a commonplace book", "essays", "24 Feb",
         R"MD(# On keeping a commonplace book

A commonplace book is a small act of attention. You copy a line, a recipe, a
question, and over time the book becomes a map of what you noticed.

## Why paper

The page does not rank or sort itself. Notes sit where you put them, next to
whatever came before. That accidental company is the point.

- [x] Write a line every morning
- [ ] Add a small index at the back
- [ ] Read one entry from a year ago

> [!note] From the desk
> The best notes are short enough to reread and specific enough to be wrong.

## A practice

Keep three kinds of entries: what you read, what you notice, and what you want
to remember. The third kind is the one worth returning to.
)MD"},
        {2, "Reading list, spring", "reading", "02 Mar",
         R"MD(# Reading list, spring

Six books, two re-reads, and one long essay that keeps moving between desks.

## March

- *The Poetics of Space* by Gaston Bachelard
- *A Pattern Language* by Christopher Alexander
- *Ways of Seeing* by John Berger

## April

- *The Hare with Amber Eyes* by Edmund de Waal
- *The Order of Time* by Carlo Rovelli
- *Essays* by Michel de Montaigne

> [!tip] Reading note
> Keep a pencil in the book. A mark in the margin is faster than a summary.
)MD"},
        {3, "Studio notes: colour studies", "studio", "18 Mar",
         R"MD(# Studio notes: colour studies

Working notes for a set of printed covers. Three colours only: a paper, an ink
and one loud signal that never touches more than a corner.

## Palette notes

| Role | Swatch | Use |
| :-- | :-- | :-- |
| Paper | Warm grey | Full field |
| Ink | Blue black | Type and rules |
| Signal | Vermilion | One marker only |

The signal should work as a stamp, not as a background. If every sheet has a red
corner, none of them do.

## Next

- [ ] Print a run on uncoated stock
- [ ] Compare two ink blacks under window light
)MD"},
        {4, "Small recipe: brown butter almonds", "kitchen", "21 Mar",
         R"MD(# Brown butter almonds

A small thing to keep beside the kettle.

## Method

1. Melt 40 g butter in a wide pan until it smells like hazelnuts.
2. Add 120 g flaked almonds and a pinch of salt.
3. Toast slowly, stirring, until the edges are deep gold.
4. Spread on parchment to cool.

> [!tip] Keep
> Store in a jar for three days. Serve over yoghurt or a plain cake.
)MD"},
        {5, "Questions for the next project", "essays", "25 Mar",
         R"MD(# Questions for the next project

A page to return to before beginning something new.

## Ask first

- What is the smallest object this could be?
- Who reads it, and at what hour?
- Which single colour earns its place?

> [!note] Rule of thumb
> If a page needs a second bright colour to explain itself, the structure is not finished.
)MD"},
    };
    return list;
}

int next_note_id() {
    static int id = 20;
    return id++;
}

Theme theme() {
    Theme t = Theme::light();
    t.bg = kPaper;
    t.surface = kPanel;
    t.surface_alt = kCard;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kIndigo;
    t.primary_fg = rgb(0xFFFFFF);
    t.danger = rgb(0xB3432C);
    t.success = kIndigo;
    t.shadow_color = rgba(0x2B2014, 32);
    t.radius_xs = 3.0f;
    t.radius_sm = 5.0f;
    t.radius_md = 8.0f;
    t.radius_lg = 10.0f;
    t.radius_xl = 14.0f;
    t.radius_panel = 8.0f;
    t.radius_input = 6.0f;
    t.font_size = 15.0f;
    return t;
}

Element serif(std::string value, float size, Color color,
              FontWeight weight = FontWeight::Regular, float lh = 1.25f) {
    return ui::label(std::move(value), size, color, weight, lh, "Gelasio");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.3f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

Note* find_note(int id) {
    for (Note& n : notes()) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

int word_count(const std::string& text) {
    int count = 0;
    bool in_word = false;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '\'') {
            if (!in_word) ++count;
            in_word = true;
        } else {
            in_word = false;
        }
    }
    return count;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 32.0).set("padding_x", 13.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "semibold").set("border", true)
        .set("border_width", 1.0).set("border_color", "#34327A")
        .set("background", "transparent").set("text_color", "#34327A")
        .set("hover_background", "#34327A").set("hover_text_color", "#FAF7F0");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element build_delete_overlay(Ui& ui, int note_id) {
    overlay::OverlayProps scrim;
    scrim.state_key = kDeleteOpen;
    scrim.opacity = 0.34f;
    scrim.background = "#2A2117";
    Element modal = overlay::build(scrim);
    const Note* note = find_note(note_id);

    Element panel = div().flex_col().gap(12.0f).w(px(420.0f)).p(24.0f)
                        .rounded(10.0f).bg(kCard).border(1.0f, kRule);
    panel.shadow(34.0f, 14.0f, rgba(0x2B2014, 52));
    panel.child(serif("Delete this note?", 23.0f, kInk, FontWeight::SemiBold));
    panel.child(ui::label(note ? std::string("\"") + note->title + "\" will be removed from the notebook."
                               : "This note will be removed from the notebook.",
                          12.5f, kMuted, FontWeight::Regular, 1.5f));
    Element actions = div().flex().items_center().justify_end().gap(8.0f).w(pct(100.0f));
    actions.child(outline_btn(ui, "Cancel", [&ui] { overlay::hide(ui, kDeleteOpen); }));
    Props dp;
    dp.set("value", "Delete").set("compact", true).set("fit_content", true)
        .set("height", 33.0).set("padding_x", 14.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "semibold").set("border", false)
        .set("background", "#B3432C").set("text_color", "#FFFFFF");
    Element del = ui.components().create("button", ui, dp);
    del.on_click([&ui, note_id] {
        auto& list = notes();
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [note_id](const Note& n) { return n.id == note_id; }),
                   list.end());
        if (!list.empty()) ui.state().set_int("mg_note", list.front().id);
        ui.state().set_int("mg_rev", ui.state().get_int("mg_rev", 0) + 1);
        overlay::hide(ui, kDeleteOpen);
        ui.request_repaint();
    });
    actions.child(del);
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kDeleteOpen);
    modal.child(panel);
    return modal;
}

Element build_note_menu(Ui& ui) {
    const int id = ui.state().get_int("mg_ctx_id", 0);
    menu::ContextMenuProps props;
    props.width = 210.0f;
    props.padding = 4.0f;
    props.gap = 2.0f;
    props.radius = 6.0f;
    props.background = "#FFFDF8";
    props.border_color = "#C8BCA8";
    props.item_height = 30.0f;
    props.item_padding = 10.0f;
    props.item_radius = 5.0f;
    props.item_text_size = 12.5f;
    props.item_text_color = "#2B241D";
    props.item_hover_background = "#EFE9DD";
    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("mg_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    add("Open note", [&ui, id] { ui.state().set_int("mg_note", id); });
    add("Duplicate note", [&ui, id] {
        if (const Note* n = find_note(id)) {
            Note copy = *n;
            copy.id = next_note_id();
            copy.title += " copy";
            notes().insert(notes().begin(), copy);
            ui.state().set_int("mg_note", copy.id);
            ui.state().set_int("mg_rev", ui.state().get_int("mg_rev", 0) + 1);
        }
    });
    add("Copy markdown", [&ui, id] {
        if (const Note* n = find_note(id)) ui.set_clipboard_text(n->content);
    });
    menu::MenuItem sep;
    sep.separator = true;
    props.items.push_back(sep);
    add("Delete note…", [&ui, id] {
        ui.state().set_int("mg_del_id", id);
        overlay::show(ui, kDeleteOpen);
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("mg_ctx_x", 240.0f))
        .top(ui.state().get_float("mg_ctx_y", 240.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("mg_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    const std::string search = ui.state().get_string("mg_search", "");
    const std::string tag_filter = ui.state().get_string("mg_tag", "");
    const bool editing = ui.state().get_bool("mg_edit", true);
    const int selected_id = ui.state().get_int("mg_note", 1);
    (void)ui.state().get_int("mg_rev", 0);

    Note* selected = find_note(selected_id);
    if (!selected && !notes().empty()) selected = &notes().front();

    Element root = div().flex().size_full().bg(kPaper).font_family("Inter");

    // ── Notebook index ──────────────────────────────────────────────────────
    Element side = div().flex_col().gap(12.0f).w(px(272.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(20.0f).bg(kPanel);
    Element brand = div().flex().items_baseline().gap(8.0f).w(pct(100.0f));
    brand.child(serif("Marginalia", 27.0f, kInk, FontWeight::SemiBold, 1.0f));
    side.child(brand);
    side.child(ui::label("a desk for reading and writing", 11.0f, kMuted, FontWeight::Regular, 1.4f));
    Element search_el = ui.components().create(
        "input", ui,
        Props{}.set("name", "mg_search").set("value", search)
            .set("placeholder", "Search the notebook").set("height", 34.0)
            .set("size", 12.0).set("padding_x", 10.0).set("radius", 6.0)
            .set("background", "#FFFDF8").set("border_color", "#C8BCA8"));
    search_el.on_text_change([&ui](const std::string& v) { ui.state().set_string("mg_search", v); });
    side.child(search_el);

    Element notes_head = div().flex().items_center().w(pct(100.0f));
    notes_head.child(serif("Notes", 17.0f, kInk, FontWeight::SemiBold));
    notes_head.child(spacer());
    if (!tag_filter.empty()) {
      Element tag_chip = div().px(8.0f).py(3.0f).rounded_full().bg(kIndigoSoft)
                             .cursor(Cursor::Hand)
                             .child(ui::label("#" + tag_filter, 10.5f, kIndigo, FontWeight::Medium));
      tag_chip.on_click([&ui] { ui.state().set_string("mg_tag", ""); });
      notes_head.child(tag_chip);
    }
    side.child(notes_head);

    std::string q = search;
    std::transform(q.begin(), q.end(), q.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    Element list = div().flex_col().gap(4.0f).grow(1.0f).basis(px(0.0f))
                       .min_h(px(0.0f)).scroll_enabled(true).scroll_key("mg_list");
    int shown = 0;
    for (const Note& n : notes()) {
        if (!tag_filter.empty() && n.tag != tag_filter) continue;
        std::string hay = n.title + " " + n.tag + " " + n.content;
        std::transform(hay.begin(), hay.end(), hay.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (!q.empty() && hay.find(q) == std::string::npos) continue;
        ++shown;
        const bool sel = selected && n.id == selected->id;
        Element row = div().flex_col().gap(3.0f).w(pct(100.0f)).p(10.0f).rounded(7.0f)
                          .bg(sel ? kCard : colors::transparent).cursor(Cursor::Hand);
        if (sel) row.border(1.0f, kRule);
        row.child(serif(n.title, 14.0f, sel ? kInk : kInk,
                        sel ? FontWeight::SemiBold : FontWeight::Regular, 1.22f));
        Element meta = div().flex().items_center().gap(6.0f);
        meta.child(mono(n.date, 9.5f, kMuted));
        meta.child(ui::label("#" + n.tag, 10.5f, sel ? kIndigo : kMuted, FontWeight::Medium));
        row.child(meta);
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kCard, 0.55f);
            row.hover_style(hover);
        }
        const int nid = n.id;
        row.on_click([&ui, nid] { ui.state().set_int("mg_note", nid); });
        row.on_right_click([&ui, nid](float, float) {
            const PointerPosition pos = ui.pointer_position();
            ui.state().set_int("mg_ctx_id", nid);
            ui.state().set_float("mg_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 230.0f)));
            ui.state().set_float("mg_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 170.0f)));
            ui.state().set_bool("mg_ctx_open", true);
        });
        list.child(row);
    }
    if (shown == 0) {
        list.child(ui::label("No notes match this search.", 12.0f, kMuted));
    }
    side.child(list);
    Element new_btn = div().flex().items_center().justify_center().gap(7.0f).h(px(36.0f))
                          .w(pct(100.0f)).rounded(7.0f).bg(kIndigo).cursor(Cursor::Hand);
    Style new_hover = new_btn.style();
    new_hover.bg = rgb(0x282661);
    new_btn.hover_style(new_hover);
    new_btn.child(ui::icon_el(pi::add, 14.0f, "#FFFFFF"));
    new_btn.child(ui::label("New note", 12.0f, colors::white, FontWeight::Medium));
    new_btn.on_click([&ui] {
        Note n;
        n.id = next_note_id();
        n.title = "Untitled note";
        n.tag = "draft";
        n.date = "Today";
        n.content = "# Untitled note\n\nStart writing here. Click any block to edit its markdown.";
        notes().insert(notes().begin(), n);
        ui.state().set_int("mg_note", n.id);
        ui.state().set_bool("mg_edit", true);
        ui.state().set_int("mg_rev", ui.state().get_int("mg_rev", 0) + 1);
        ui.request_repaint();
    });
    side.child(new_btn);
    root.child(side);

    // ── Document ────────────────────────────────────────────────────────────
    const std::string source = selected ? selected->content : std::string();
    auto document = markdown::parse_cached(source);
    Element doc_col = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                          .h(pct(100.0f)).bg(kPaper);

    Element toolbar = div().flex().items_center().gap(10.0f).h(px(46.0f)).px(20.0f)
                          .w(pct(100.0f)).bg(kPaper);
    toolbar.child(serif(selected ? selected->title : "Notebook", 13.5f, kMuted,
                        FontWeight::Regular, 1.1f));
    toolbar.child(spacer());
    toolbar.child(ui::label("Word count " + std::to_string(word_count(source)), 10.5f, kMuted));
    Element edit_wrap = div().flex().items_center().gap(8.0f);
    toggle::SwitchProps es;
    es.checked = editing;
    es.track_color = "#E4DCCD";
    es.track_on_color = "#34327A";
    es.border_width = 1.0f;
    es.border_color = "#C8BCA8";
    es.thumb_color = "#FFFFFF";
    es.thumb_on_color = "#FFFFFF";
    es.on_change = [&ui](bool v) { ui.state().set_bool("mg_edit", v); };
    edit_wrap.child(toggle::build(es, ui));
    edit_wrap.child(ui::label("Block editing", 11.5f, kMuted));
    toolbar.child(edit_wrap);
    doc_col.child(toolbar);
    doc_col.child(ui::rule(with_alpha(kRule, 0.8f)));

    Element doc_scroll = div().flex_col().grow(1.0f).basis(px(0.0f)).min_h(px(0.0f))
                             .w(pct(100.0f)).p(24.0f).scroll_enabled(true)
                             .scroll_key("mg_doc_" + std::to_string(selected ? selected->id : 0));
    Element doc_paper = div().flex_col().w(pct(100.0f)).min_h(px(100.0f));
    doc_paper.p(22.0f).bg(kCard).border(1.0f, with_alpha(kRule, 0.85f)).rounded(3.0f);
    if (selected) {
        const int note_id = selected->id;
        markdown::ViewProps mp;
        mp.source = source;
        mp.key = "mg_doc";
        mp.editing = editing;
        mp.scroll = false;
        mp.copy_button = true;
        mp.show_properties = true;
        mp.on_edit = [&ui, note_id](uint32_t begin, uint32_t end, std::string_view text) {
            if (Note* n = find_note(note_id)) {
                if (begin <= end && end <= n->content.size()) {
                    n->content.replace(begin, end - begin, text);
                }
                ui.state().set_int("mg_rev", ui.state().get_int("mg_rev", 0) + 1);
            }
        };
        mp.typography.font_family = "Gelasio";
        mp.typography.size = 15.0f;
        mp.typography.line_height = 1.65f;
        mp.typography.block_gap = 14.0f;
        mp.typography.max_width = 650.0f;
        mp.typography.text = kInk;
        mp.typography.muted = kMuted;
        mp.typography.heading = kInk;
        mp.typography.link = kIndigo;
        mp.typography.border = kRule;
        mp.typography.code_bg = kPanel;
        mp.typography.code_family = "JetBrains Mono";
        mp.typography.quote_bar = kIndigo;
        Element doc = markdown::view(ui, mp);
        doc.w(pct(100.0f));
        doc_paper.child(doc);
    }
    doc_scroll.child(doc_paper);
    doc_col.child(doc_scroll);
    root.child(doc_col);

    // Resizable outline / info panel.
    resize::ResizeProps split;
    split.axis = resize::ResizeAxis::Horizontal;
    split.handle = resize::ResizeHandle::Hairline;
    split.thickness = 1.0f;
    split.ratio = 0.79f;
    split.min_a = 520.0f;
    split.min_b = 220.0f;
    split.radius = 0.0f;
    split.key = "mg_split";
    root.child(resize::build(split, ui));

    Element insp = div().flex_col().gap(12.0f).min_w(px(0.0f)).h(pct(100.0f))
                       .p(18.0f).bg(kPanel).scroll_enabled(true).scroll_key("mg_insp");
    insp.child(serif("Outline", 17.0f, kInk, FontWeight::SemiBold));
    Element outline_box = div().flex_col().gap(2.0f).w(pct(100.0f));
    if (document) {
        outline_box.child(markdown::outline(ui, *document, "mg_doc", 3));
    }
    insp.child(outline_box);
    insp.child(ui::rule(kRule));
    insp.child(serif("Tags", 17.0f, kInk, FontWeight::SemiBold));
    Element tags_col = div().flex_col().gap(2.0f).w(pct(100.0f));
    std::vector<std::string> all_tags;
    for (const Note& n : notes()) {
        if (std::find(all_tags.begin(), all_tags.end(), n.tag) == all_tags.end()) {
            all_tags.push_back(n.tag);
        }
    }
    for (const std::string& tag : all_tags) {
        int count = 0;
        for (const Note& n : notes()) if (n.tag == tag) ++count;
        const bool active = tag_filter == tag;
        Element row = div().flex().items_center().gap(8.0f).w(pct(100.0f)).px(8.0f).py(5.0f)
                          .rounded(6.0f).bg(active ? kIndigoSoft : colors::transparent)
                          .cursor(Cursor::Hand);
        row.child(ui::label("#" + tag, 12.0f, active ? kIndigo : kInk, FontWeight::Medium));
        row.child(spacer());
        row.child(mono(std::to_string(count), 10.0f, active ? kIndigo : kMuted));
        if (!active) {
            Style hover = row.style();
            hover.bg = with_alpha(kCard, 0.6f);
            row.hover_style(hover);
        }
        row.on_click([&ui, tag, active] {
            ui.state().set_string("mg_tag", active ? "" : tag);
        });
        tags_col.child(row);
    }
    insp.child(tags_col);
    insp.child(ui::rule(kRule));
    insp.child(serif("Note", 17.0f, kInk, FontWeight::SemiBold));
    if (selected) {
        Element meta = div().flex_col().gap(5.0f).w(pct(100.0f));
        meta.child(ui::label(selected->title, 12.5f, kInk, FontWeight::Medium, 1.35f));
        meta.child(mono(selected->date + " / " + std::to_string(word_count(source)) + " words",
                        10.0f, kMuted));
        meta.child(ui::label("Edit blocks directly on the page, or switch block editing off to read.",
                             10.5f, kMuted, FontWeight::Regular, 1.45f));
        insp.child(meta);
    }
    root.child(insp);

    if (ui.state().get_bool("mg_ctx_open", false)) root.child(build_note_menu(ui));
    if (overlay::open(ui, kDeleteOpen)) {
        root.child(build_delete_overlay(ui, ui.state().get_int("mg_del_id", 0)));
    }
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Marginalia";
    options.width = 1340;
    options.height = 860;
    options.size_limits.min_width = 1000;
    options.size_limits.min_height = 640;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Regular.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Medium.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-SemiBold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Bold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Italic.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}