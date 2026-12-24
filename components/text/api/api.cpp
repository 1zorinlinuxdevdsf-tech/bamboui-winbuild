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

Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, float weight) {
    TextProps props;
    props.value.assign(value);
    props.size = size * g_text_scale;
    props.weight = font_weight_from(weight);
    props.weight_num = weight;
    props.font_family = std::string(font_family);
    props.line_height = 1.3f;
    props.runs = markdown::parse(value, props.weight, weight);
    return txt::measure(txt::default_font(), props, value, max_width);
}

Metrics measure(std::string_view value, float size, float max_width,
                std::string_view font_family, float weight, bool italic) {
    TextProps props;
    props.value.assign(value);
    props.size = size * g_text_scale;
    props.weight = font_weight_from(weight);
    props.weight_num = weight;
    props.font_family = std::string(font_family);
    props.line_height = 1.3f;
    props.markdown = false;
    TextRun run;
    run.text = std::string(value);
    run.weight = props.weight;
    run.weight_num = weight;
    run.italic = italic;
    props.runs = {run};
    return txt::measure(txt::default_font(), props, value, max_width);
}

bool set_default_font(std::string_view path) {
    return txt::set_default_font(path);
}

bool load_font_file(std::string_view path) { return txt::load_font_file(path); }

void scan_system_fonts() { txt::scan_system_fonts(); }

bool scan_system_fonts_step(std::size_t max_files) {
    return txt::scan_system_fonts_step(max_files);
}

bool set_default_family(std::string_view family) { return txt::set_default_family(family); }

bool resolve_google_font_files(std::string_view css_url, bool allow_network,
                               std::vector<std::string>& out_paths) {
    return txt::resolve_google_font_files(css_url, allow_network, out_paths);
}

bool load_google_fonts(std::string_view css_url) { return txt::load_google_fonts(css_url); }

void set_text_scale(float scale) { g_text_scale = scale > 0.0f ? scale : 1.0f; }

float text_scale() { return g_text_scale; }

} // namespace bamboo::txt::api
