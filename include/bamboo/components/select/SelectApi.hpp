#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/select/SelectTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>

namespace bamboo {
class Ui;
} // namespace bamboo

namespace bamboo::select {

// The open flag lives in the host's state under this key, so it survives a
// rebuild (and a hot reload) without the caller tracking it.
std::string open_key(const SelectProps& props);

// Builds the trigger and, while open, the menu panel below it.
Element build(Ui& ui, const SelectProps& props);

// Closes the panel from anywhere, for example a global shortcut.
void close(Ui& ui, const SelectProps& props);

// Generic Props form used by ComponentRegistry: the trigger comes from the
// manifest, but options are typed C++ data, so a registry-built select opens an
// empty panel.
Props to_props(const SelectProps& props);

} // namespace bamboo::select
