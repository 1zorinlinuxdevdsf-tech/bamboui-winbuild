// Public surface: view(), outline(), parse() and the registry builder. The
// registry form is what ui.components().create("markdown", …) uses; the typed
// form takes ViewProps directly and is the one apps should reach for.

#include "../ui/MarkdownUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>

namespace bamboo::markdown {

Element view(Ui& ui, std::string_view source) {
    ViewProps props;
    props.source = std::string(source);
    return ui::document(ui, props);
}

Element view(Ui& ui, const ViewProps& props) { return ui::document(ui, props); }

Element outline(Ui& ui, const Document& doc, std::string_view key, int max_level) {
    return ui::outline(ui, doc, key, max_level);
}

Props to_props(const ViewProps& props) {
    Props out;
    out.set("source", props.source);
    out.set("key", props.key);
    out.set("selectable", props.selectable);
    out.set("streaming", props.streaming);
    out.set("scroll", props.scroll);
    out.set("copy_button", props.copy_button);
    out.set("line_numbers", props.line_numbers);
    out.set("highlight", props.highlight);
    out.set("show_properties", props.show_properties);
    out.set("footnotes_section", props.footnotes_section);
    out.set("code_max_height", double(props.code_max_height));
    out.set("gfm", props.options.gfm);
    out.set("obsidian", props.options.obsidian);
    out.set("math", props.options.math);
    out.set("frontmatter", props.options.frontmatter);
    out.set("emoji", props.options.emoji);
    out.set("html", props.options.html);
    out.set("size", double(props.typography.size));
    out.set("line_height", double(props.typography.line_height));
    out.set("max_width", double(props.typography.max_width));
    out.set("virtualize", props.virtualize);
    out.set("virtual_width", double(props.virtual_width));
    out.set("virtual_height", double(props.virtual_height));
    out.set("virtual_overscan", double(props.virtual_overscan));
    return out;
}

} // namespace bamboo::markdown

namespace {

using namespace bamboo;

markdown::ViewProps to_view_props(const Props& props) {
    markdown::ViewProps out;
    out.source = props.string("source");
    out.key = props.string("key", "md");
    out.selectable = props.boolean("selectable", true);
    out.streaming = props.boolean("streaming", false);
    out.scroll = props.boolean("scroll", false);
    out.copy_button = props.boolean("copy_button", true);
    out.line_numbers = props.boolean("line_numbers", false);
    out.highlight = props.boolean("highlight", true);
    out.show_properties = props.boolean("show_properties", true);
    out.footnotes_section = props.boolean("footnotes_section", true);
    out.code_max_height = static_cast<float>(props.number("code_max_height", 0.0));
    out.options.gfm = props.boolean("gfm", true);
    out.options.obsidian = props.boolean("obsidian", true);
    out.options.math = props.boolean("math", true);
    out.options.frontmatter = props.boolean("frontmatter", true);
    out.options.emoji = props.boolean("emoji", true);
    out.options.html = props.boolean("html", true);
    out.typography.size = static_cast<float>(props.number("size", 0.0));
    out.typography.line_height = static_cast<float>(props.number("line_height", 1.6));
    out.typography.max_width = static_cast<float>(props.number("max_width", 0.0));
    out.virtualize = props.boolean("virtualize", false);
    out.virtual_width = static_cast<float>(props.number("virtual_width", 0.0));
    out.virtual_height = static_cast<float>(props.number("virtual_height", 0.0));
    out.virtual_overscan = static_cast<float>(props.number("virtual_overscan", 400.0));
    return out;
}

Element build_markdown(Ui& ui, const Props& props) {
    return markdown::ui::document(ui, to_view_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(markdown, build_markdown)