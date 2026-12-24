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

#include "build.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <sys/wait.h>
#endif

namespace bamboo::hot {
namespace {

std::string shell_quote(const std::string& value) {
#if defined(_WIN32)
    std::string quoted = "\"";
    for (const char c : value) {
        if (c == '"') quoted += "\\\"";
        else if (c == '\\') quoted += "\\\\";
        else quoted += c;
    }
    quoted += "\"";
    return quoted;
#else
    std::string quoted = "'";
    for (const char c : value) {
        if (c == '\'') {
            quoted += "'\\''";
        } else {
            quoted += c;
        }
    }
    quoted += "'";
    return quoted;
#endif
}

bool ends_with(const std::string& value, const char* suffix) {
    const std::string tail(suffix);
    return value.size() >= tail.size() &&
           value.compare(value.size() - tail.size(), tail.size(), tail) == 0;
}

// Ninja already records the wall time of every edge it ran, so the reload can
// report compile time and link time without wrapping the compiler — and
// without guessing when a build system is not Ninja.
void read_ninja_log(const std::string& build_dir, long long since_ns,
                    BuildResult& result) {
    const std::string path = build_dir + "/.ninja_log";
    std::FILE* file = std::fopen(path.c_str(), "r");
    if (!file) return;

    enum class Kind { Compile, Link, Banner };
    struct Row {
        std::string output;
        double ms = 0.0;
        Kind kind = Kind::Compile;
    };
    std::vector<Row> rows;

    char line[4096];
    while (std::fgets(line, sizeof line, file) != nullptr) {
        if (line[0] == '#' || line[0] == '\n') continue;
        long long start = 0;
        long long end = 0;
        long long mtime = 0;
        int consumed = 0;
        if (std::sscanf(line, "%lld\t%lld\t%lld\t%n", &start, &end, &mtime, &consumed) != 3 ||
            consumed <= 0) {
            continue;
        }
        // Entries written by earlier builds say nothing about this one.
        if (mtime < since_ns || end < start) continue;

        std::string output(line + consumed);
        const size_t tab = output.find('\t');
        if (tab != std::string::npos) output.resize(tab);
        while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) {
            output.pop_back();
        }

        Row row;
        row.output = std::move(output);
        row.ms = double(end - start);
        if (ends_with(row.output, ".o") || ends_with(row.output, ".obj")) {
            row.kind = Kind::Compile;
        } else if (ends_with(row.output, ".gch") || ends_with(row.output, ".pch")) {
            // The precompiled banner is compile work too, just not a unit.
            row.kind = Kind::Banner;
        } else if (ends_with(row.output, ".so") || ends_with(row.output, ".dylib") ||
                   ends_with(row.output, ".dll")) {
            row.kind = Kind::Link;
        } else {
            continue;
        }
        rows.push_back(std::move(row));
    }
    std::fclose(file);

    // Ninja records an edge again after restatting it (a glob re-check restarts
    // part of the plan), so one build leaves two rows for the same output. The
    // last row is the real one, and an edge is one unit no matter how often it
    // was written down.
    std::vector<Row> edges;
    for (const Row& row : rows) {
        const auto same = std::find_if(edges.begin(), edges.end(),
                                       [&row](const Row& other) {
                                           return other.output == row.output;
                                       });
        if (same != edges.end()) {
            same->ms = row.ms;
            continue;
        }
        edges.push_back(row);
    }

    for (const Row& edge : edges) {
        if (edge.kind == Kind::Link) {
            result.link_ms += edge.ms;
            continue;
        }
        result.compile_ms += edge.ms;
        if (edge.kind == Kind::Compile) ++result.units;
    }
}

} // namespace

BuildResult run_build(const std::string& build_dir, const std::string& target,
                      const std::string& tool) {
    const auto start = std::chrono::steady_clock::now();
    BuildResult result;
    if (build_dir.empty() || target.empty()) {
        result.log = "hot: no build directory or target configured";
        return result;
    }

    const long long start_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count();

    std::string command;
    if (!tool.empty()) {
        command = shell_quote(tool) + " -C " + shell_quote(build_dir) + " " +
                  shell_quote(target);
    } else {
        command = "cmake --build " + shell_quote(build_dir) + " --target " +
                  shell_quote(target);
    }
    command += " 2>&1";

#if defined(_WIN32)
    std::FILE* pipe = ::_popen(command.c_str(), "r");
#else
    std::FILE* pipe = ::popen(command.c_str(), "r");
#endif
    if (!pipe) {
        result.log = "hot: cannot start the build";
        return result;
    }

    char buffer[4096];
    while (std::fgets(buffer, sizeof buffer, pipe) != nullptr) {
        result.log += buffer;
        // Keep the tail: the last error is what matters, and a failing build
        // must not hold megabytes in the overlay.
        if (result.log.size() > 48 * 1024) {
            result.log.erase(0, result.log.size() - 32 * 1024);
        }
    }

#if defined(_WIN32)
    const int status = ::_pclose(pipe);
    result.ok = status == 0;
    result.exit_code = status;
#else
    const int status = ::pclose(pipe);
    result.ok = status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    result.exit_code = (status != -1 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
#endif
    result.ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start)
                    .count();
    read_ninja_log(build_dir, start_ns, result);

    // Not every generator writes .ninja_log: Make prints one "Building CXX"
    // banner per edge instead. Without this the overlay would report a
    // successful reload as "0 units, 0 ms". Per-edge timing is unavailable
    // there, so the build's wall time stands in for the compile time.
    if (result.units == 0 && result.compile_ms == 0.0) {
        for (size_t at = result.log.find("Building CXX"); at != std::string::npos;
             at = result.log.find("Building CXX", at + 1)) {
            ++result.units;
        }
        if (result.units > 0) result.compile_ms = result.ms;
    }
    return result;
}

} // namespace bamboo::hot
