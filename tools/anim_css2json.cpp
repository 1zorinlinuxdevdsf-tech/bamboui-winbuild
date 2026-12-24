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

// Converts a CSS @keyframes + animation snippet into a BamboUI schema v2
// clip JSON (data only). Reads a file argument or stdin when the path is "-".
#include <bamboo/anim/CssParser.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace {

void usage() {
    std::fprintf(stderr,
                 "usage: bamboo_anim_css2json [options] <input.css | ->\n"
                 "  --id <clip id>          override the generated id\n"
                 "  --scope <scope>         clip scope (default: derived from id)\n"
                 "  --target <target>       '*' or component id\n"
                 "  --role <role>           clip role (default: css)\n"
                 "  --trigger <trigger>     hover|press|click|toggle|loop|enter|exit|state|manual\n"
                 "  --description <text>    human description\n"
                 "  --inspiration <text>    source note/link\n"
                 "  --animation <css>       explicit animation shorthand/declarations\n"
                 "  --keyframes <name>      explicit @keyframes block name\n");
}

} // namespace

int main(int argc, char** argv) {
    bamboo::anim::CssParseOptions options;
    std::string input_path;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        const auto value = [&](const char* flag) -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "error: missing value for %s\n", flag);
                std::exit(2);
            }
            return std::string(argv[++i]);
        };
        if (arg == "-h" || arg == "--help") {
            usage();
            return 0;
        } else if (arg == "--id") options.id = value("--id");
        else if (arg == "--scope") options.scope = value("--scope");
        else if (arg == "--target") options.target = value("--target");
        else if (arg == "--role") options.role = value("--role");
        else if (arg == "--trigger") options.trigger = value("--trigger");
        else if (arg == "--description") options.description = value("--description");
        else if (arg == "--inspiration") options.inspiration = value("--inspiration");
        else if (arg == "--animation") options.animation = value("--animation");
        else if (arg == "--keyframes") options.keyframes_name = value("--keyframes");
        else if (!arg.empty() && arg.front() == '-') {
            std::fprintf(stderr, "error: unknown option %s\n", std::string(arg).c_str());
            usage();
            return 2;
        } else {
            input_path = std::string(arg);
        }
    }
    std::string css;
    if (input_path.empty() || input_path == "-") {
        css.assign(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
    } else {
        std::ifstream stream(input_path, std::ios::binary);
        if (!stream) {
            std::fprintf(stderr, "error: cannot read %s\n", input_path.c_str());
            return 1;
        }
        css.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
    const bamboo::anim::CssParseResult result = bamboo::anim::css_to_clip_json(css, options);
    for (const std::string& warning : result.warnings) {
        std::fprintf(stderr, "warning: %s\n", warning.c_str());
    }
    if (!result.ok) {
        std::fprintf(stderr, "error: %s\n", result.error.c_str());
        return 1;
    }
    std::fwrite(result.json.data(), 1, result.json.size(), stdout);
    return 0;
}
