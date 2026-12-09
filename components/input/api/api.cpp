#include <bamboo/components/input/InputApi.hpp>

#include <bamboo/components/input/InputSyntax.hpp>

#include <string>

#include "../logic/InputLogic.hpp"

namespace bamboo::field {

Element build(const InputProps& props) {
    const InputProps values = logic::resolve(props);

    // One text node owns the whole field: its rect is the I-beam hit area and
    // its text is what the core edits. Background/border are painted on it too.
    const bool placeholder = values.value.empty();
    Element root = text(placeholder ? values.placeholder : values.value);
    syntax::apply(root, values);
    root.editable();
    if (placeholder) root.text_placeholder(true);
    root.key(values.name.empty() ? "input_" + std::to_string(root.id()) : values.name);

    return root;
}

} // namespace bamboo::field
