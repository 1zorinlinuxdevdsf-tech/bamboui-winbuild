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

// Localized labels and the shared Copy button (code, table, math). The
// Labels struct is the only place English fallbacks live; Labels::translate
// lets any host override every string by key.

#include "MarkdownUi.hpp"

#include <bamboo/ui/cursor.hpp>

namespace bamboo::markdown::ui {

namespace {

const std::string* label_field(const Labels& labels, std::string_view key) {
    if (key == "copy") return &labels.copy;
    if (key == "copied") return &labels.copied;
    if (key == "copy_table") return &labels.copy_table;
    if (key == "copy_math") return &labels.copy_math;
    if (key == "copy_markdown") return &labels.copy_markdown;
    if (key == "copy_html") return &labels.copy_html;
    if (key == "copy_plain") return &labels.copy_plain;
    if (key == "properties") return &labels.properties;
    if (key == "footnotes") return &labels.footnotes;
    if (key == "details") return &labels.details;
    if (key == "code") return &labels.code;
    if (key == "outline") return &labels.outline;
    if (key == "toc") return &labels.toc;
    if (key == "image_unavailable") return &labels.image_unavailable;
    if (key == "image_loading") return &labels.image_loading;
    if (key == "image_blocked") return &labels.image_blocked;
    if (key == "footnote_back") return &labels.footnote_back;
    if (key == "edit_block") return &labels.edit_block;
    if (key == "task_checkbox") return &labels.task_checkbox;
    return nullptr;
}

} // namespace

std::string label_with_fallback(const Ctx& ctx, std::string_view key,
                                std::string_view fallback) {
    const std::string* field = label_field(ctx.labels, key);
    const std::string_view base = field && !field->empty() ? std::string_view(*field) : fallback;
    if (ctx.labels.translate) {
        std::string translated = ctx.labels.translate(key, base);
        if (!translated.empty()) return translated;
    }
    return std::string(base);
}

std::string label(const Ctx& ctx, std::string_view key) {
    static const std::string empty;
    const std::string* field = label_field(ctx.labels, key);
    if (!field) {
        if (ctx.labels.translate) return ctx.labels.translate(key, key);
        return std::string(key);
    }
    return label_with_fallback(ctx, key, *field);
}

Element copy_button(Ctx& ctx, const std::string& code, const std::string& stable_key,
                    std::string_view text_key) {
    const std::string copied_key = stable_key + "#copied";
    const bool copied = ctx.ui.state().get_int(copied_key, 0) != 0;
    Element button = div().px(8.0f).py(3.0f).rounded(ctx.theme.radius_sm)
                         .bg(copied ? with_alpha(ctx.theme.primary, 0.18f)
                                    : with_alpha(ctx.surface, 0.7f))
                         .cursor(Cursor::Hand);
    const std::string text_key_s = copied ? std::string("copied")
                                          : (text_key.empty() ? std::string("copy")
                                                              : std::string(text_key));
    Element text_el = text(label(ctx, text_key_s));
    text_el.text_size(ctx.size * 0.74f).font_family(ctx.family)
        .text_color(copied ? ctx.theme.primary : ctx.muted)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    button.child(std::move(text_el));
    Ui* ui = &ctx.ui;
    button.on_click([ui, code, copied_key]() {
        ui->set_clipboard_text(code);
        ui->state().set_int(copied_key, 1);
        ui->request_repaint();
        ui->schedule_after(1.2f, [ui, copied_key]() {
            ui->state().set_int(copied_key, 0);
            ui->request_repaint();
        });
    });
    return button;
}

} // namespace bamboo::markdown::ui
