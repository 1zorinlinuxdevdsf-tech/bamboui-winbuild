#pragma once

#include "../buffer/buffer.hpp"
#include "../selection/selection.hpp"
#include "../syntax_client/syntax_engine.hpp"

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
