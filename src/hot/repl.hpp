#pragma once
#include <bamboo/core/hot.hpp>

#include <memory>
#include <string>

namespace bamboo::hot {

// What one save cost.
//
// `chunks` is the honest unit: a compiler accepts declarations, not lines, so
// the smallest thing that can be re-parsed is one top-level declaration — and
// that is exactly what a save re-parses. Nothing that came before or after it
// is touched: code that calls it keeps calling its entry, which is moved to the
// new body.
struct ReloadResult {
    bool ok = true;
    int files = 0;   // source files that had a changed declaration
    int chunks = 0;  // declarations re-parsed (and entries redirected)
    double parse_ms = 0.0;
    double codegen_ms = 0.0;
    std::string error{};
};

// Compiles the app's own sources inside the running process.
//
// A save does not start a compiler: the session that parsed the framework
// headers at startup is still alive and holds the AST of the whole app, so the
// work is a front end pass over the declarations that changed, codegen for
// those, and a jump written into the entry of the function that was live. No
// process, no precompiled banner reload, no link, no dlopen, and no re-parse of
// anything that did not change.
class ReplEngine {
public:
    // True when this build was compiled with a clang that can interpret C++.
    static bool available();

    ReplEngine();
    ~ReplEngine();
    ReplEngine(const ReplEngine&) = delete;
    ReplEngine& operator=(const ReplEngine&) = delete;

    // Opens the interpreter with the app's own include path and defines, then
    // parses the framework headers once. This is the only expensive step.
    bool open(const Config& config, std::string* error);

    // Parses every source of the app, once, and publishes the entry points.
    ReloadResult load();

    // Reads the sources again and re-parses only the declarations that
    // changed, then redirects their entries. On a compile error nothing is
    // redirected, so a broken save keeps the previous generation running.
    ReloadResult reload();

    // Declarations currently loaded, header excluded.
    [[nodiscard]] int chunks() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace bamboo::hot
