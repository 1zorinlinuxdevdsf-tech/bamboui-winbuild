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

#pragma once

#include "../buffer/buffer.hpp"
#include "../selection/selection.hpp"
#include "../syntax_client/syntax_engine.hpp"

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/text_run.hpp>
#include <bamboo/ui/theme.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::code_editor::logic {

// Everything a decoration may read. Painting is expressed as data
// (LineDecor), so decorations never touch Elements and stay unit-testable.
struct DecorationContext {
    const EditorBuffer& buffer;
    const SyntaxEngine& syntax;
    const Theme& theme;
    const Selection& selection;
    // Spaces/tabs marker mode for this paint (props + per-editor override).
    WhitespaceMode whitespace = WhitespaceMode::Selection;
    float font_size = 14.0f;
    std::string font_family;
    // Width of a string in the editor font (viewport-supplied measure).
    std::function<float(std::string_view)> measure;
};

struct LineDecor {
    std::vector<TextRun> runs; // full-line styled runs (highlight)
    struct Rect {
        float x = 0.0f;
        float w = 0.0f;
        Color color{};
    };
    std::vector<Rect> rects;
    struct VLine {
        float x = 0.0f;
        Color color{};
    };
    std::vector<VLine> vlines;
    // Glyphs made of geometry, placed over the line's own advance: a dot per
    // space, an arrow across a tab. Emitted by WhitespaceDecoration; the line
    // painter only turns them into small rounded rects / triangles.
    struct Marker {
        float x = 0.0f;
        float w = 0.0f;
        Color color{};
        bool tab = false;
    };
    std::vector<Marker> markers;
    // Diagnostic/search underlines, in line-local pixels. Styles match the
    // public UnderlineStyle: wavy (errors/warnings), dotted (hints), double.
    struct Underline {
        float x = 0.0f;
        float w = 0.0f;
        Color color{};
        UnderlineStyle style = UnderlineStyle::Wavy;
    };
    std::vector<Underline> underlines;
    std::string gutter_suffix; // e.g. fold chevron after the line number
};

// One paint layer over the editor. A decoration is a folder: the query/config
// it consumes plus this contract. The registry instantiates only the
// decorations whose inputs the syntax provider actually supplies.
class Decoration {
public:
    virtual ~Decoration() = default;

    virtual void on_buffer_changed(uint32_t dirty_start, uint32_t dirty_end) {
        (void)dirty_start;
        (void)dirty_end;
    }
    // Refresh cached ranges for the visible window before lines are painted.
    virtual void prepare(uint32_t first_line, uint32_t last_line,
                         const DecorationContext& ctx) {
        (void)first_line;
        (void)last_line;
        (void)ctx;
    }
    virtual void decorate_line(uint32_t line, LineDecor& out,
                               const DecorationContext& ctx) = 0;
};

} // namespace bamboo::code_editor::logic
