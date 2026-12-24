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

// bui: the BamboUI porter CLI.
//
//   bui --port --web --to --native page.html
//   bui --port --web --to --native page.html -o out.cpp --css extra.css
//
// Web -> native is implemented. Native -> web resolves through the same
// registry and lands in F6 of the port plan.

#include <bamboo/port/emit.hpp>
#include <bamboo/port/pipeline.hpp>
#include <bamboo/port/registry.hpp>

#include "../src/cascade.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef BAMBOO_PORT_REGISTRY
#define BAMBOO_PORT_REGISTRY "registry"
#endif

// The project version comes from CMake, never from a literal here.
#ifndef BAMBOO_PORT_VERSION
#define BAMBOO_PORT_VERSION "0.0.0"
#endif

namespace {

constexpr const char* kVersion = BAMBOO_PORT_VERSION;

struct Options {
    std::string input;
    std::string output;
    std::string registry = BAMBOO_PORT_REGISTRY;
    std::string from = "web";
    std::string to = "native";
    std::string function_name = "build_port";
    std::vector<std::string> stylesheets;
    bool components = false;
    bool select = false;
    std::string dir = ".";
    std::string assets;
    std::string viewport = "1280x800";
    bool print = false;
    bool port = false;
};

bool read_file(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

std::string default_output(const std::string& input) {
    const std::size_t slash = input.find_last_of("/\\");
    const std::size_t dot = input.find_last_of('.');
    const std::string stem =
        (dot == std::string::npos || (slash != std::string::npos && dot < slash))
            ? input
            : input.substr(0, dot);
    return stem + "_port.cpp";
}

std::string directory_of(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

void usage() {
    std::cout << "bui " << kVersion << " - BamboUI porter\n"
              << "\n"
              << "usage:\n"
              << "  bui --port --web --to --native <page.html> [-o out.cpp]\n"
              << "\n"
              << "options:\n"
              << "  -o, --out <path>       output file (default: <page>_port.cpp)\n"
              << "  --css <path>           extra stylesheet to bundle (repeatable)\n"
              << "  --assets <dir>         map remote image URLs to files in <dir> (same name)\n"
              << "  --viewport <WxH>       window media queries are evaluated for (default 1280x800)\n"
              << "  --registry <dir>       equivalence registry directory\n"
              << "  --components           emit native components instead of elements\n"
              << "  --name <fn>            generated function name (default: build_port)\n"
              << "  --print                write the generated code to stdout\n"
              << "  --select               interactively pick the HTML and CSS files\n"
              << "  --dir <path>           directory to scan in --select mode (default: .)\n"
              << "  --from/--to <web|native>\n"
              << "  -h, --help\n";
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    std::vector<std::string> args(argv + 1, argv + argc);

    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        const auto next = [&](const char* missing) -> std::string {
            if (i + 1 >= args.size()) {
                std::cerr << "bui: missing value for " << missing << "\n";
                return {};
            }
            return args[++i];
        };

        if (arg == "-h" || arg == "--help") {
            usage();
            return 0;
        } else if (arg == "--port") {
            options.port = true;
        } else if (arg == "--web") {
            options.from = "web";
        } else if (arg == "--native") {
            options.to = "native";
        } else if (arg == "--from") {
            // `--web` / `--native` are also accepted as the value of the flag.
            if (i + 1 < args.size() && (args[i + 1] == "--web" || args[i + 1] == "--native")) {
                options.from = args[++i].substr(2);
            } else {
                options.from = next("--from");
            }
        } else if (arg == "--to") {
            if (i + 1 < args.size() && (args[i + 1] == "--web" || args[i + 1] == "--native")) {
                options.to = args[++i].substr(2);
            } else {
                options.to = next("--to");
            }
        } else if (arg == "-o" || arg == "--out") {
            options.output = next("--out");
        } else if (arg == "--css") {
            const std::string path = next("--css");
            if (!path.empty()) options.stylesheets.push_back(path);
        } else if (arg == "--registry") {
            const std::string path = next("--registry");
            if (!path.empty()) options.registry = path;
        } else if (arg == "--assets") {
            const std::string path = next("--assets");
            if (!path.empty()) options.assets = path;
        } else if (arg == "--viewport") {
            const std::string size = next("--viewport");
            if (!size.empty()) options.viewport = size;
        } else if (arg == "--name") {
            const std::string name = next("--name");
            if (!name.empty()) options.function_name = name;
        } else if (arg == "--components") {
            options.components = true;
        } else if (arg == "--print") {
            options.print = true;
        } else if (arg == "--select") {
            options.select = true;
        } else if (arg == "--dir") {
            const std::string path = next("--dir");
            if (!path.empty()) options.dir = path;
        } else if (!arg.empty() && arg.front() == '-') {
            std::cerr << "bui: unknown option " << arg << "\n";
            return 1;
        } else if (options.input.empty()) {
            options.input = arg;
        } else {
            std::cerr << "bui: unexpected argument " << arg << "\n";
            return 1;
        }
    }

    if (!options.port) {
        usage();
        return 1;
    }

    // Interactive file selection: when --select is given or no input file was
    // passed on the command line, scan the chosen directory for .html/.htm
    // and .css files and let the user pick them from the terminal.
    if (options.select || options.input.empty()) {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::is_directory(options.dir, ec)) {
            std::cerr << "bui: not a directory: " << options.dir << "\n";
            return 1;
        }

        auto collect = [&](const std::string& ext) {
            std::vector<std::string> out;
            for (auto& e : fs::directory_iterator(options.dir, ec)) {
                if (!e.is_regular_file()) continue;
                if (e.path().extension() == ext) out.push_back(e.path().string());
            }
            std::sort(out.begin(), out.end());
            return out;
        };

        std::vector<std::string> htmls = collect(".html");
        std::vector<std::string> htm = collect(".htm");
        htmls.insert(htmls.end(), htm.begin(), htm.end());
        std::sort(htmls.begin(), htmls.end());

        if (htmls.empty()) {
            std::cerr << "bui: no .html/.htm files found in " << options.dir << "\n";
            return 1;
        }

        std::cout << "HTML files in " << options.dir << ":\n";
        for (std::size_t i = 0; i < htmls.size(); ++i) {
            std::cout << "  " << (i + 1) << ") " << htmls[i] << "\n";
        }
        std::cout << "Select HTML file [1-" << htmls.size() << "]: ";
        std::string line;
        if (!std::getline(std::cin, line)) return 1;
        try {
            const std::size_t idx = static_cast<std::size_t>(std::stoul(line));
            if (idx < 1 || idx > htmls.size()) throw std::out_of_range("idx");
            options.input = htmls[idx - 1];
        } catch (...) {
            std::cerr << "bui: invalid selection\n";
            return 1;
        }

        std::vector<std::string> csss = collect(".css");
        if (!csss.empty()) {
            std::cout << "\nCSS files in " << options.dir << ":\n";
            for (std::size_t i = 0; i < csss.size(); ++i) {
                std::cout << "  " << (i + 1) << ") " << csss[i] << "\n";
            }
            std::cout << "Select CSS files (comma-separated numbers, 'all', or empty for none): ";
            if (std::getline(std::cin, line)) {
                std::string trimmed = line;
                while (!trimmed.empty() && (trimmed.back() == '\n' || trimmed.back() == '\r' || trimmed.back() == ' ')) trimmed.pop_back();
                std::size_t start = 0;
                while (start < trimmed.size() && trimmed[start] == ' ') ++start;
                trimmed = trimmed.substr(start);
                if (trimmed == "all") {
                    for (const auto& c : csss) options.stylesheets.push_back(c);
                } else if (!trimmed.empty()) {
                    std::stringstream ss(trimmed);
                    std::string token;
                    while (std::getline(ss, token, ',')) {
                        token.erase(std::remove(token.begin(), token.end(), ' '), token.end());
                        if (token.empty()) continue;
                        try {
                            const std::size_t idx = static_cast<std::size_t>(std::stoul(token));
                            if (idx < 1 || idx > csss.size()) throw std::out_of_range("idx");
                            options.stylesheets.push_back(csss[idx - 1]);
                        } catch (...) {
                            std::cerr << "bui: invalid CSS selection: " << token << "\n";
                            return 1;
                        }
                    }
                }
            }
        }
    }

    if (options.input.empty()) {
        usage();
        return 1;
    }
    if (options.from == "native" || options.to == "web") {
        std::cerr << "bui: native -> web resolves through the same registry but is not "
                     "implemented yet (port plan F6)\n";
        return 1;
    }
    if (options.from != "web" || options.to != "native") {
        std::cerr << "bui: supported route is --web --to --native\n";
        return 1;
    }

    std::string html;
    if (!read_file(options.input, html)) {
        std::cerr << "bui: cannot read " << options.input << "\n";
        return 1;
    }

    std::vector<std::string> stylesheets;
    for (const std::string& path : options.stylesheets) {
        std::string css;
        if (!read_file(path, css)) {
            std::cerr << "bui: cannot read stylesheet " << path << "\n";
            return 1;
        }
        stylesheets.push_back(std::move(css));
    }

    std::string error;
    auto registry = bamboo::port::Registry::load(options.registry, &error);
    if (!registry) {
        std::cerr << "bui: registry error: " << error << "\n";
        return 1;
    }

    // A <link rel="stylesheet" href="..."> is resolved next to the input file,
    // so a page ports with its own stylesheet and no extra flags.
    const std::string base = directory_of(options.input);
    const bamboo::port::SheetLoader loader = [base](std::string_view href)
        -> std::optional<std::string> {
        const std::string ref(href);
        if (ref.rfind("http://", 0) == 0 || ref.rfind("https://", 0) == 0 ||
            ref.rfind("//", 0) == 0 || ref.rfind("data:", 0) == 0) {
            return std::nullopt;
        }
        const std::string path =
            (!ref.empty() && (ref.front() == '/' || ref.front() == '\\')) ? ref : base + ref;
        std::string text;
        if (!read_file(path, text)) return std::nullopt;
        return text;
    };

    // Media queries are evaluated for the window the port targets, so the
    // desktop rules win at desktop sizes.
    {
        std::string spec = options.viewport;
        std::replace(spec.begin(), spec.end(), 'X', 'x');
        const std::size_t x = spec.find('x');
        if (x != std::string::npos) {
            try {
                const float width = std::stof(spec.substr(0, x));
                const float height = std::stof(spec.substr(x + 1));
                bamboo::port::set_viewport(width, height);
            } catch (...) {
            }
        }
    }

    bamboo::port::PortResult result =
        bamboo::port::port_document(html, stylesheets, *registry, loader);
    if (!result.root) {
        std::cerr << "bui: nothing ported\n";
        for (const auto& [gap, count] : result.report.gaps()) {
            std::cerr << "  gap x" << count << "  " << gap << "\n";
        }
        return 2;
    }

    bamboo::port::EmitOptions emit_options;
    emit_options.function_name = options.function_name;
    emit_options.source = options.input;
    emit_options.components = options.components;

    int mapped_assets = 0;
    if (!options.assets.empty()) {
        mapped_assets = bamboo::port::map_remote_assets(*result.root, options.assets);
        bamboo::port::apply_image_intrinsics(*result.root);
    }

    const std::string code =
        bamboo::port::emit_cpp(*result.root, *registry, result.report, emit_options);

    if (options.print) {
        std::cout << code;
    } else {
        const std::string output =
            options.output.empty() ? default_output(options.input) : options.output;
        std::ofstream out(output, std::ios::binary);
        if (!out) {
            std::cerr << "bui: cannot write " << output << "\n";
            return 1;
        }
        out << code;
        std::cout << "bui " << kVersion << " - web -> native\n"
                  << "  in      " << options.input << "\n"
                  << "  out     " << output << "\n";
    }

    // With --print, stdout carries the generated code and the summary goes to
    // stderr so the output stays pipeable.
    std::ostream& info = options.print ? std::cerr : std::cout;
    bool first_gap = true;
    info << "  mapped  " << result.report.mapped_count() << " declarations\n"
         << "  states  " << result.report.state_count() << "\n"
         << "  gaps    " << result.report.gap_count() << "\n";
    if (!options.assets.empty()) {
        info << "  assets  " << mapped_assets << " remote URL(s) mapped to "
             << options.assets << "\n";
    }
    for (const auto& [gap, count] : result.report.gaps()) {
        if (first_gap) {
            info << "  ----\n";
            first_gap = false;
        }
        info << "  x" << count << "  " << gap << "\n";
    }
    for (const auto& note : result.report.notes()) {
        info << "  note  " << note << "\n";
    }
    for (const auto& drop : result.report.dropped()) {
        info << "  drop  " << drop << "\n";
    }
    return 0;
}
