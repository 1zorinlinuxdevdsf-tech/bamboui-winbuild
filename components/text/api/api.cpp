#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/components/text/TextMarkdown.hpp>

#include "text/text_internal.hpp"

namespace bamboo::txt::api {

namespace {
float g_text_scale = 1.0f;
}

Metrics measure(std::string_view value, float size) {
    return measure(value, size, 0.0f);
}

Metrics measure(std::string_view value, float size, float max_width) {
    TextProps props;
    props.value.assign(value);
    props.size = size * g_text_scale;
    props.line_height = 1.3f;
    props.runs = markdown::parse(value, props.weight);
    return txt::measure(txt::default_font(), props, value, max_width);
}

Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, FontWeight weight) {
    TextProps props;
    props.value.assign(value);
    props.size = size * g_text_scale;
    props.weight = weight;
    props.font_family = std::string(font_family);
    props.line_height = 1.3f;
    props.runs = markdown::parse(value, props.weight);
    return txt::measure(txt::default_font(), props, value, max_width);
}

Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, FontWeight weight, bool italic) {
    TextProps props;
    props.value.assign(value);
    props.size = size * g_text_scale;
    props.weight = weight;
    props.font_family = std::string(font_family);
    props.line_height = 1.3f;
    props.markdown = false;
    TextRun run;
    run.text = std::string(value);
    run.weight = weight;
    run.italic = italic;
    props.runs = {run};
    return txt::measure(txt::default_font(), props, value, max_width);
}

bool set_default_font(std::string_view path) {
    return txt::set_default_font(path);
}

bool load_font_file(std::string_view path) { return txt::load_font_file(path); }

void scan_system_fonts() { txt::scan_system_fonts(); }

bool set_default_family(std::string_view family) { return txt::set_default_family(family); }

bool load_google_fonts(std::string_view css_url) { return txt::load_google_fonts(css_url); }

void set_text_scale(float scale) { g_text_scale = scale > 0.0f ? scale : 1.0f; }

float text_scale() { return g_text_scale; }

} // namespace bamboo::txt::api
