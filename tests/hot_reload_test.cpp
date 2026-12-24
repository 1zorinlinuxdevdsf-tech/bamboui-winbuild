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

// Hot reload end-to-end: compiles a real module with the project's compiler,
// loads it, edits the source, recompiles, swaps, and checks that host state and
// the rejection paths behave. No window and no GPU are involved.

#include <bamboo/component/registry.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/hot.hpp>

#include "hot/module.hpp"
#include "hot/supervisor.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#if defined(__GNUC__) || defined(__clang__)
#define HOT_TEST_POPEN popen
#define HOT_TEST_PCLOSE pclose
#else
#define HOT_TEST_POPEN _popen
#define HOT_TEST_PCLOSE _pclose
#endif

namespace {

int g_failures = 0;

void check(bool condition, const char* label) {
    std::printf("  %s %s\n", condition ? "ok  " : "FAIL", label);
    if (!condition) ++g_failures;
}

struct TestUi final : bamboo::Ui {
    bamboo::Frame frame;
    bamboo::Theme theme_value = bamboo::Theme::dark();
    bamboo::ComponentRegistry registry;

    bamboo::Theme& theme() override { return theme_value; }
    bamboo::ComponentRegistry& components() override { return registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 320.0f; }
    float height() const override { return 200.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

std::string quote(const std::string& value) { return "'" + value + "'"; }

// A minimal app module: the four contract symbols and one text node whose
// content is the label, so a swap is observable in the built tree.
std::string module_source(const std::string& label, const std::string& abi) {
    return "#include <bamboo/core/hot_module.hpp>\n"
           "BAMBOO_MODULE_EXPORT const char* bamboo_module_abi() { return \"" +
           abi +
           "\"; }\n"
           "BAMBOO_MODULE_EXPORT const void* bamboo_module_frame() {\n"
           "    return static_cast<const void*>(&::bamboo::detail::frame());\n"
           "}\n"
           "BAMBOO_MODULE_EXPORT void bamboo_module_install(::bamboo::ComponentRegistry&) {}\n"
           "BAMBOO_MODULE_EXPORT ::bamboo::Element bamboo_module_build(::bamboo::Ui&) {\n"
           "    return ::bamboo::text(\"" +
           label + "\");\n}\n";
}

bool compile(const std::filesystem::path& source, const std::filesystem::path& output,
             std::string* log) {
    const std::string command =
        quote(BAMBOO_TEST_COMPILER) +
        " -std=c++20 -shared -fPIC -fvisibility=hidden -fvisibility-inlines-hidden" +
        " -I" + quote(BAMBOO_TEST_INCLUDE_DIR) + " -I" + quote(BAMBOO_TEST_GENERATED_DIR) +
        " " + quote(source.string()) + " -L" + quote(BAMBOO_TEST_LIBRARY_DIR) + " -lbamboo" +
        " -Wl,-rpath," + quote(BAMBOO_TEST_LIBRARY_DIR) + " -o " + quote(output.string()) +
        " 2>&1";

    std::FILE* pipe = HOT_TEST_POPEN(command.c_str(), "r");
    if (!pipe) {
        if (log) *log = "cannot start the compiler";
        return false;
    }
    char buffer[2048];
    if (log) log->clear();
    while (std::fgets(buffer, sizeof buffer, pipe) != nullptr) {
        if (log) *log += buffer;
    }
    const int status = HOT_TEST_PCLOSE(pipe);
    return status != -1 && status == 0;
}

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream out(path);
    out << content;
}

std::string build_text(TestUi& ui, const std::unique_ptr<bamboo::hot::Module>& module) {
    ui.frame.reset();
    ui.frame.begin(320.0f, 200.0f, 1);
    const bamboo::Element root = module->build(ui);
    if (!root.valid()) return "<invalid>";
    return ui.frame.node(root.id()).text;
}

std::string read_all(const std::filesystem::path& path) {
    std::ifstream in(path);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string replace_once(std::string source, const std::string& from,
                         const std::string& to) {
    const size_t at = source.find(from);
    if (at != std::string::npos) source.replace(at, from.size(), to);
    return source;
}

// Polls the supervisor until it swaps a new generation or reports an error.
bool wait_for_swap(bamboo::hot::Supervisor& supervisor, int generation) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(120);
    while (std::chrono::steady_clock::now() < deadline) {
        supervisor.poll();
        if (!supervisor.status().error.empty()) return false;
        if (supervisor.status().generation > generation) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
    }
    return false;
}

// Polls until the watcher and the build settle, so an edit made right after
// another one is measured on its own. Bounded: never waits forever.
void settle(bamboo::hot::Supervisor& supervisor) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    auto last_change = std::chrono::steady_clock::now();
    const int started_at = supervisor.status().generation;
    int last_generation = started_at;
    while (std::chrono::steady_clock::now() < deadline) {
        supervisor.poll();
        const bool building = std::string(supervisor.status().phase) == "building";
        if (supervisor.status().generation != last_generation) {
            last_generation = supervisor.status().generation;
            last_change = std::chrono::steady_clock::now();
        }
        // Quiet is not enough: the save that was just written must have been
        // built, or the next edit lands in the same build and every count that
        // follows is one too high.
        if (!building && last_generation != started_at &&
            std::chrono::steady_clock::now() - last_change >
                std::chrono::milliseconds(400)) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
}

bool tree_has(const bamboo::Frame& frame, const std::string& needle) {
    for (size_t i = 0; i < frame.node_count(); ++i) {
        if (frame.node(bamboo::NodeId(i)).text.find(needle) != std::string::npos) return true;
    }
    return false;
}

} // namespace

int main() {
    namespace fs = std::filesystem;
    const fs::path directory = BAMBOO_TEST_MODULE_DIR;
    fs::create_directories(directory);

    TestUi ui;
    bamboo::detail::set_frame(&ui.frame);
    // State lives in the host, so it must survive a swap.
    ui.state().set_int("counter", 7);

    check(bamboo::hot::config() == nullptr, "a plain build has no hot config");
    check(bamboo::hot::abi_hash() != nullptr && *bamboo::hot::abi_hash() != '\0',
          "the core exports an abi hash");

    // ── Generation 1 ────────────────────────────────────────────────────────
    const fs::path source = directory / "generation.cpp";
    const fs::path first = directory / "generation.1.so";
    write_file(source, module_source("v1", bamboo::hot::abi_hash()));

    std::string log;
    check(compile(source, first, &log), "module 1 compiles");

    std::string error;
    auto module = bamboo::hot::Module::load(first.string(), &error);
    check(module != nullptr, "module 1 loads");
    if (!module) {
        std::printf("       %s\n", error.c_str());
        return 1;
    }
    check(build_text(ui, module) == "v1", "module 1 builds its tree");

    // ── Edit + rebuild + reload ─────────────────────────────────────────────
    const fs::path second = directory / "generation.2.so";
    write_file(source, module_source("v2", bamboo::hot::abi_hash()));
    check(compile(source, second, &log), "module 2 compiles after the edit");

    auto replacement = bamboo::hot::Module::load(second.string(), &error);
    check(replacement != nullptr, "module 2 loads while module 1 is still mapped");
    if (replacement) {
        check(build_text(ui, replacement) == "v2", "the swap shows the edited view");
        check(ui.state().get_int("counter") == 7, "host state survives the swap");
        module = std::move(replacement);
    }

    // ── Rejection paths ─────────────────────────────────────────────────────
    const fs::path foreign = directory / "foreign.so";
    write_file(source, module_source("v3", "not-this-core"));
    if (compile(source, foreign, &log)) {
        error.clear();
        auto rejected = bamboo::hot::Module::load(foreign.string(), &error);
        check(rejected == nullptr, "a module from a different core is rejected");
        check(error.find("ABI") != std::string::npos, "the rejection names the ABI");
    } else {
        check(false, "the mismatched module compiles");
    }

    const fs::path broken = directory / "broken.so";
    write_file(source, "this is not C++\n");
    check(!compile(source, broken, &log), "a broken source fails the build");
    check(!log.empty(), "the build log is captured for the overlay");

    // ── The example app, through the real supervisor ────────────────────────
    // Same watcher, same `cmake --build --target`, same staging and swap the
    // window uses: only the drawing is replaced by a headless frame.
    {
        const fs::path view = BAMBOO_HOT_EXAMPLE_VIEW;
        const std::string original = read_all(view);
        if (original.empty()) {
            check(false, "the example view source is readable");
            return 1;
        }

        bamboo::hot::Config config;
        config.enabled = true;
        config.module_path = BAMBOO_HOT_EXAMPLE_MODULE;
        config.build_dir = BAMBOO_TEST_BUILD_DIR;
        config.build_target = BAMBOO_HOT_EXAMPLE_TARGET;
        config.stage_dir = (directory / "stage").string();
        // The generator's own tool, exactly like the window: no `cmake --build`
        // wrapper in the path a save takes.
        config.build_tool = BAMBOO_TEST_BUILD_TOOL;
        config.debounce_ms = 30.0;
        config.watch = {view.parent_path().string()};

        TestUi example_ui;
        bamboo::load_components(example_ui.registry);
        bamboo::detail::set_frame(&example_ui.frame);

        bamboo::hot::Supervisor supervisor(
            config, bamboo::hot::Supervisor::Hooks{
                        [&example_ui] { example_ui.frame.reset(); }, [] {}});

        const bool loaded = supervisor.status().active;
        check(loaded || !supervisor.status().error.empty(),
              "the example module is found or reported");

        const int before = supervisor.status().generation;
        const std::string marker = "hot-reload-marker-7319";
        const std::string needle = "**BamboUI**";
        const size_t at = original.find(needle);
        if (at == std::string::npos) {
            check(false, "the example view has its title text");
            return 1;
        }
        write_file(view, original.substr(0, at) + "**BamboUI " + marker + "**" +
                              original.substr(at + needle.size()));

        bool reloaded = false;
        const auto deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(120);
        while (std::chrono::steady_clock::now() < deadline) {
            supervisor.poll();
            if (supervisor.status().generation > before &&
                supervisor.status().error.empty()) {
                reloaded = true;
                break;
            }
            if (!supervisor.status().error.empty()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
        check(reloaded, "saving the example view rebuilds and swaps the module");
        std::printf("       gen %d · total %.0f ms (espera %.0f · compilar %.0f · "
                    "enlazar %.0f · swap %.1f) · %d unidad(es)\n",
                    supervisor.status().generation, supervisor.status().total_ms,
                    supervisor.status().detect_ms, supervisor.status().compile_ms,
                    supervisor.status().link_ms, supervisor.status().swap_ms,
                    supervisor.status().units);
        check(supervisor.status().total_ms > 0.0 &&
                  supervisor.status().detect_ms >= 0.0 &&
                  supervisor.status().compile_ms > 0.0,
              "the reload reports where its time went");

        if (reloaded) {
            example_ui.frame.reset();
            example_ui.frame.begin(900.0f, 600.0f, 1);
            const bamboo::Element root = supervisor.build(
                example_ui, [](bamboo::Ui& ui) { return bamboo::div().size_full(); });
            check(root.valid(), "the swapped view builds a tree");
            check(tree_has(example_ui.frame, marker), "the tree contains the edited text");
        }

        // main.cpp is app code too: the window and the theme come from the
        // module, so editing the title or the size is live as well.
        const fs::path main_source = BAMBOO_HOT_EXAMPLE_MAIN;
        const std::string main_original = read_all(main_source);
        const std::string size_line = "options.width = 900;";
        if (main_original.find(size_line) == std::string::npos) {
            check(false, "the example main declares its window size");
        } else {
            check(supervisor.window() != nullptr && supervisor.theme() != nullptr,
                  "the app's window and theme come from the module");
            const int before_window = supervisor.status().generation;
            write_file(main_source,
                       replace_once(main_original, size_line, "options.width = 953;"));
            check(wait_for_swap(supervisor, before_window),
                  "editing main.cpp rebuilds and swaps the module");
            check(supervisor.window() != nullptr && supervisor.window()->width == 953,
                  "the edited window size reaches the host");
            check(supervisor.theme() != nullptr, "the theme is still readable after the swap");
            write_file(main_source, main_original);
            settle(supervisor);
        }

        // One file per card: saving a card recompiles that translation unit and
        // relinks, instead of rebuilding the whole view.
        const fs::path card_source = BAMBOO_HOT_EXAMPLE_CARD;
        const std::string card_original = read_all(card_source);
        const std::string volume_label = "\"Volumen: \"";
        if (card_original.find(volume_label) == std::string::npos) {
            check(false, "the slider card has its label");
        } else {
            const int before_card = supervisor.status().generation;
            write_file(card_source,
                       replace_once(card_original, volume_label, "\"Volumen 1: \""));
            check(wait_for_swap(supervisor, before_card),
                  "editing one card rebuilds and swaps the module");
            std::printf("       gen %d · total %.0f ms (compilar %.0f · enlazar %.0f) · "
                        "%d unidad(es)\n",
                        supervisor.status().generation, supervisor.status().total_ms,
                        supervisor.status().compile_ms, supervisor.status().link_ms,
                        supervisor.status().units);
            check(supervisor.status().units == 1,
                  "only the edited card is recompiled");
            example_ui.frame.reset();
            example_ui.frame.begin(900.0f, 600.0f, 1);
            const bamboo::Element card_root = supervisor.build(
                example_ui, [](bamboo::Ui& ui) { return bamboo::div().size_full(); });
            check(card_root.valid() && tree_has(example_ui.frame, "Volumen 1:"),
                  "the edited card reaches the frame");
            write_file(card_source, card_original);
            const int after_card = supervisor.status().generation;
            wait_for_swap(supervisor, after_card);
        }

        // Leave the checkout and the build tree exactly as they were found.
        write_file(view, original);
        const int restored_at = supervisor.status().generation;
        const auto restore_deadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(120);
        while (std::chrono::steady_clock::now() < restore_deadline) {
            supervisor.poll();
            if (supervisor.status().generation > restored_at ||
                !supervisor.status().error.empty()) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
        example_ui.frame.reset();
        check(supervisor.status().error.empty(), "the restore reload ends without error");
        bamboo::detail::set_frame(nullptr);
    }

    bamboo::detail::set_frame(nullptr);
    std::printf("%s\n", g_failures == 0 ? "all hot reload tests passed"
                                        : "hot reload tests failed");
    return g_failures == 0 ? 0 : 1;
}
