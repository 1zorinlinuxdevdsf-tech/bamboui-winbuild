#pragma once
#include <bamboo/ui/text_run.hpp>
#include <string>
#include <vector>
#include <memory>

namespace bamboo::code_editor {

// A syntax provider computes styled runs for a text.
// Any component/host can implement this to provide its own highlighting
// (tree-sitter, LSP, regex, hand-rolled, ...).
struct CodeSyntaxProvider {
    virtual ~CodeSyntaxProvider() = default;
    virtual std::vector<TextRun> provide(const std::string& text) const = 0;
};

// Built-in basic C++ highlighting (comments, strings, chars, preprocessor).
struct BuiltinCppSyntax : CodeSyntaxProvider {
    std::vector<TextRun> provide(const std::string& text) const override;
};

// Install a custom provider (replaces the builtin).
void set_custom_syntax_provider(std::unique_ptr<CodeSyntaxProvider> provider);

// The active provider (builtin by default).
const CodeSyntaxProvider* active_syntax_provider();

// Runs for a code editor given its syntax mode: "cpp" (builtin), "custom"
// (uses the installed custom provider), or "none" (no runs).
std::vector<TextRun> syntax_runs(const std::string& text, const std::string& syntax);
}
