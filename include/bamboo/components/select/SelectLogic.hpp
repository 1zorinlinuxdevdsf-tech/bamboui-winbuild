#pragma once
#include <bamboo/components/select/SelectTypes.hpp>

#include <string>

namespace bamboo::select::logic {

SelectProps resolve(SelectProps props);

// What a row reports: its value, or its label when the value is empty.
std::string option_value(const menu::MenuItem& item);

// True when the row is the current option.
bool is_selected(const SelectProps& props, const menu::MenuItem& item);

} // namespace bamboo::select::logic
