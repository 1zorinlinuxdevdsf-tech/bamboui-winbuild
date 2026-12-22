#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// Options for the CSS -> BamboUI schema v2 clip converter.
struct CssParseOptions {
    // Empty id derives "<scope>/css/<keyframes name>".
    std::string id;
    // Empty scope is derived from the id prefix; empty target becomes "*" for
    // global clips or the scope id otherwise.
    std::string scope;
    std::string target;
    std::string role = "css";
    std::string trigger = "manual";
    // Empty description becomes "Converted from CSS @keyframes <name>.".
    std::string description;
    std::string inspiration;
    // Explicit animation shorthand (or longhand declarations) to use instead
    // of the animation declarations found in the CSS document.
    std::string animation;
    // Explicit @keyframes block name; otherwise the name referenced by the
    // animation declaration (or the first block) is used.
    std::string keyframes_name;
};

struct CssParseResult {
    bool ok = false;
    std::string json;
    std::string keyframes_name;
    std::string animation_name;
    std::vector<std::string> warnings;
    std::string error;
};

// Converts a real CSS snippet (one or more @keyframes blocks plus a rule with
// animation shorthand or longhands) into a BamboUI schema v2 clip JSON.
// Unsupported properties/functions are reported in warnings and skipped.
CssParseResult css_to_clip_json(std::string_view css, const CssParseOptions& options = {});

} // namespace bamboo::anim
