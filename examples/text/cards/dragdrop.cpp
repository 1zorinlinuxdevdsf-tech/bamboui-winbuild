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

// Drag & drop card: two lanes, items that can be dropped on a lane or on
// another item, and a group of two chips that always travel together.

#include "cards.hpp"

#include <bamboo/components/dragdrop/DragDropApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>

#include <string>

using namespace bamboo;

namespace text_example {

namespace {

constexpr const char* kLanePrefix = "dd_lane_";
constexpr const char* kLastAction = "dd_last";
constexpr const char* kBothWays = "dd_both_ways";

struct ItemDef {
    const char* key;
    const char* label;
    const char* lane;
    const char* group; // empty for a solo item
};

constexpr ItemDef kItems[] = {
    {"diseno", "Diseño", "pending", ""},
    {"build", "Build", "pending", ""},
    {"tests", "Tests", "done", ""},
    {"docs", "Docs", "done", ""},
    // Same non-empty group: grabbing one of these moves both.
    {"adjuntos", "Adjuntos", "pending", "lote"},
    {"firma", "Firma", "done", "lote"},
};

constexpr ItemDef kLanes[] = {
    {"pending", "Pendiente", "", ""},
    {"done", "Hecho", "", ""},
};

std::string lane_state_key(std::string_view item) {
    return std::string(kLanePrefix) + std::string(item);
}

std::string lane_of(Ui& ui, std::string_view item, std::string_view fallback) {
    const std::string key = lane_state_key(item);
    return ui.state().get_string(key, fallback);
}

Element small_text(Ui& ui, const Theme& t, std::string value, float size) {
    Element node =
        ui.components().create("text", ui, Props{}.set("value", value).set("size", size));
    node.text_color(t.fg_muted);
    return node;
}

} // namespace

Element dragdrop_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Drag & Drop · cualquier componente sobre cualquier otro"));

    // When this is on, a drop target is dragged too: A can rest on B and B on A.
    const bool both_ways = ui.state().get_bool(kBothWays, true);

    Element lanes = div().flex().gap(8.0f).w(pct(100.0f));

    for (const ItemDef& lane_def : kLanes) {
        const std::string lane_id = lane_def.key;
        const bool hovered = dragdrop::target() == lane_id;

        Element lane = div()
                           .flex_col()
                           .gap(6.0f)
                           .p(8.0f)
                           .w(pct(50.0f))
                           .min_h(px(112.0f))
                           .bg(hovered ? t.surface_alt : t.surface)
                           .border(1.0f, hovered ? t.fg : t.border)
                           .rounded(10.0f);
        // The key is the identity the gesture reports through dragdrop::target().
        lane.key(lane_id);

        dragdrop::DragDropProps target;
        target.mode = "drop";
        target.accepts = "*";
        dragdrop::apply(lane, target);

        lane.on_drop([&ui, lane_id, label = std::string(lane_def.label)](const DropEvent& e) {
            for (const std::string& moved : e.items) {
                ui.state().set_string(lane_state_key(moved), lane_id);
            }
            ui.state().set_string(kLastAction,
                                  "\"" + e.item + "\" reposa en \"" + label + "\"");
        });

        Element header = small_text(ui, t, lane_def.label, 11.0f);
        lane.child(header);

        int placed = 0;
        for (const ItemDef& item : kItems) {
            if (lane_of(ui, item.key, item.lane) != lane_id) continue;
            ++placed;

            const bool carried = dragdrop::moving(item.key);
            Element chip = div()
                               .flex()
                               .items_center()
                               .gap(6.0f)
                               .py(5.0f)
                               .px(9.0f)
                               .full_width()
                               .bg(item.group[0] != '\0' ? t.surface_alt : t.surface)
                               .border(1.0f, item.group[0] != '\0' ? t.fg_muted : t.border)
                               .rounded(8.0f);
            chip.opacity(carried ? 0.7f : 1.0f);

            constexpr float dot_size = 6.0f;
            chip.child(div()
                           .size(px(dot_size), px(dot_size))
                           .rounded_full()
                           .bg(item.group[0] != '\0' ? t.fg : t.fg_muted));

            Element label = ui.components().create(
                "text", ui, Props{}.set("value", item.label).set("size", 12.0));
            label.text_color(t.fg);
            chip.child(label);

            dragdrop::DragDropProps source;
            source.mode = both_ways ? "both" : "drag";
            source.key = item.key;
            source.group = item.group;
            // A card only accepts other cards, never a lane: the payload keys
            // and the group name are the whole matching rule.
            source.accepts = "lote,diseno,build,tests,docs,adjuntos,firma";
            dragdrop::apply(chip, source);

            if (both_ways) {
                // Dropping A on B makes A rest where B is, and the whole group
                // of A travels with it.
                chip.on_drop([&ui, key = std::string(item.key),
                              label_text = std::string(item.label),
                              home = std::string(item.lane)](const DropEvent& e) {
                    // Where the target sits right now is where the payload rests.
                    const std::string resting = lane_of(ui, key, home);
                    for (const std::string& moved : e.items) {
                        ui.state().set_string(lane_state_key(moved), resting);
                    }
                    ui.state().set_string(kLastAction, "\"" + e.item + "\" reposa sobre \"" +
                                                           label_text + "\"");
                });
            }

            lane.child(chip);
        }

        if (placed == 0) lane.child(small_text(ui, t, "Suelta aquí", 11.0f));
        lanes.child(lane);
    }

    card.child(lanes);

    // Turning this off leaves the right lane as a plain target: the left lane
    // still receives items, it just cannot be picked up.
    Element toggle_row = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    toggle::SwitchProps both_switch;
    both_switch.checked = both_ways;
    both_switch.on_change = [&ui](bool next) { ui.state().set_bool(kBothWays, next); };
    toggle_row.child(toggle::build(both_switch, ui));
    toggle_row.child(small_text(ui, t, "Destino arrastrable (B → A)", 12.0f));
    card.child(toggle_row);

    Element status = small_text(
        ui, t, "Última acción: " + ui.state().get_string(kLastAction, "ninguna"), 11.0f);
    card.child(status);

    return card;
}

} // namespace text_example
