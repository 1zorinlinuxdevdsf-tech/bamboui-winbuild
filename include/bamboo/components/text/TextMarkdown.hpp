#pragma once
#include <bamboo/ui/text_run.hpp>
#include <string_view>
#include <vector>

namespace bamboo::txt::markdown {

// Parses the inline markdown used by the text component. The returned runs
// keep the original order and only split where the style changes.
//
// Supported: **strong**, *emphasis*, ***both***, ~~strikethrough~~,
// `code`, [links](https://example.com), ![images](url), reference links,
// <autolinks>, bare URLs, backslash escapes, entities and hard breaks.
std::vector<TextRun> parse(std::string_view value,
                           FontWeight base_weight = FontWeight::Regular,
                           float base_weight_num = 0.0f);

} // namespace bamboo::txt::markdown
