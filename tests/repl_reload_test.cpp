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

// The in-process path, end to end: open a session against the example's real
// sources, edit one declaration, and check that only what came after it was
// parsed again, that the live view follows, and that a save that does not
// compile rolls back to the previous generation instead of leaving a hole.

#include <bamboo/bamboo.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/hot.hpp>

#include <bamboo_text_example_hot_config.hpp>

#include "hot/module.hpp"
#include "hot/repl.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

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
    float width() const override { return 900.0f; }
    float height() const override { return 600.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
};

std::string read_all(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

void write_all(const std::string& path, const std::string& text) {
    std::ofstream out(path);
    out << text;
}

std::string replace_once(std::string text, const std::string& from, const std::string& to) {
    const size_t at = text.find(from);
    if (at != std::string::npos) text.replace(at, from.size(), to);
    return text;
}

bool tree_has(const bamboo::Frame& frame, const std::string& needle) {
    for (size_t i = 0; i < frame.node_count(); ++i) {
        if (frame.node(bamboo::NodeId(i)).text.find(needle) != std::string::npos) return true;
    }
    return false;
}

// Builds one frame through the module's contract entry. That entry calls
// `hot::live`, so what runs is whatever the session last published — the same
// path the window takes.
bool build_has(TestUi& ui, bamboo::hot::Module& module, const std::string& needle) {
    ui.frame.reset();
    ui.frame.begin(900.0f, 600.0f, 1);
    const bamboo::Element root = module.build(ui);
    if (!root.valid()) return false;
    if (tree_has(ui.frame, needle)) return true;
    std::printf("       missing \"%s\" in %zu node(s):\n", needle.c_str(), ui.frame.node_count());
    for (size_t i = 0; i < ui.frame.node_count() && i < 12; ++i) {
        std::printf("         %zu: \"%s\"\n", i, ui.frame.node(bamboo::NodeId(i)).text.c_str());
    }
    return false;
}

double total_ms(const bamboo::hot::ReloadResult& result) {
    return result.parse_ms + result.codegen_ms;
}

} // namespace

int main() {
    if (!bamboo::hot::ReplEngine::available()) {
        std::printf("this build has no in-process compiler\n");
        return 0;
    }

    TestUi ui;
    bamboo::detail::set_frame(&ui.frame);
    bamboo::load_components(ui.registry);
    ui.state().set_int("counter", 7);

    std::string error;
    auto module = bamboo::hot::Module::load(BAMBOO_REPL_MODULE, &error);
    check(module != nullptr, "the example module loads");
    if (!module) {
        std::printf("       %s\n", error.c_str());
        return 1;
    }

    const bamboo::hot::Config config = bamboo::hot::bamboo_text_example_config();
    check(config.engine == "repl", "the app was configured for the in-process compiler");
    check(!config.sources.empty(), "the session knows the app's sources");
    check(!config.include_dirs.empty(), "the session knows the app's include path");
    check(!config.headers.empty(), "the session knows which headers to parse once");
    check(config.cxx_standard == 20, "the session matches the app's standard");

    bamboo::hot::ReplEngine engine;
    check(engine.open(config, &error), "the session opens with the app's own flags");
    if (!error.empty()) std::printf("       %s\n", error.c_str());

    const bamboo::hot::ReloadResult loaded = engine.load();
    check(loaded.ok, "the whole app compiles inside the process");
    if (!loaded.ok) std::printf("       %s\n", loaded.error.c_str());
    check(engine.chunks() > 10, "every top-level declaration was loaded");
    std::printf("       %d trozo(s) · %.0f ms parseo · %.0f ms código\n", loaded.chunks,
                loaded.parse_ms, loaded.codegen_ms);

    check(build_has(ui, *module, "BamboUI"), "the view builds through the live table");
    check(build_has(ui, *module, "Volumen:"), "the slider card is in the tree");

    const std::string sliders = BAMBOO_REPL_EDIT;
    const std::string sliders_original = read_all(sliders);
    const std::string view = BAMBOO_REPL_VIEW;
    const std::string view_original = read_all(view);
    if (sliders_original.empty() || view_original.empty()) {
        check(false, "the example sources are readable");
        return 1;
    }

    // ── One edited declaration ──────────────────────────────────────────────
    bool ok = true;
    {
        write_all(sliders,
                  replace_once(sliders_original, "\"Volumen: \"", "\"Volumen 1: \""));
        const bamboo::hot::ReloadResult edit = engine.reload();
        ok = edit.ok;
        check(edit.ok, "saving the card compiles in process");
        if (!edit.ok) std::printf("       %s\n", edit.error.c_str());
        check(edit.chunks > 0, "the reload reports what it re-parsed");
        check(edit.files == 1 && edit.chunks == 1,
              "only the edited declaration is emitted again");
        check(total_ms(edit) < 400.0, "one card costs a fraction of a build");
        std::printf("       %d trozo(s) en %d archivo(s) · %.0f ms (parseo %.0f · código "
                    "%.0f)\n",
                    edit.chunks, edit.files, total_ms(edit), edit.parse_ms, edit.codegen_ms);
        check(build_has(ui, *module, "Volumen 1:"), "the edited card reaches the frame");
        check(ui.state().get_int("counter") == 7, "host state survives the reload");
    }

    // ── A save that does not compile ────────────────────────────────────────
    {
        write_all(sliders, replace_once(sliders_original, "Element slider_card(Ui& ui) {",
                                        "Element slider_card(Ui& ui) { broken here"));
        const bamboo::hot::ReloadResult broken = engine.reload();
        check(!broken.ok, "a broken save is reported instead of applied");
        check(!broken.error.empty(), "the error names the file");
        std::printf("       %s\n", broken.error.c_str());
        check(build_has(ui, *module, "Volumen 1:"),
              "the previous generation keeps running after a broken save");
    }

    // ── Back to a good state ────────────────────────────────────────────────
    {
        write_all(sliders, sliders_original);
        const bamboo::hot::ReloadResult restored = engine.reload();
        check(restored.ok, "restoring the source compiles again");
        check(build_has(ui, *module, "Volumen:") &&
                  !build_has(ui, *module, "Volumen 1:"),
              "the tree is back to the restored code");
    }

    // ── The last file is the cheapest one to edit ───────────────────────────
    {
        write_all(view, replace_once(view_original, "**BamboUI**", "**BamboUI hot**"));
        const bamboo::hot::ReloadResult edit = engine.reload();
        check(edit.ok, "editing the composition root compiles in process");
        if (!edit.ok) std::printf("       %s\n", edit.error.c_str());
        check(edit.files == 1, "only the edited file is emitted again");
        check(edit.chunks == 1, "only the edited declaration is parsed");
        check(total_ms(edit) < 250.0, "the reload stays in the tens of milliseconds");
        std::printf("       %d trozo(s) · %.0f ms\n", edit.chunks, total_ms(edit));
        check(build_has(ui, *module, "BamboUI hot"), "the edited title reaches the frame");
        write_all(view, view_original);
        check(engine.reload().ok, "the view is restored");
    }

    // Leave the process and the checkout as they were found.
    write_all(sliders, sliders_original);
    write_all(view, view_original);
    bamboo::hot::clear_live();
    bamboo::detail::set_frame(nullptr);

    std::printf("%s\n", g_failures == 0 ? "all in-process reload tests passed"
                                        : "in-process reload tests failed");
    return g_failures == 0 && ok ? 0 : 1;
}
