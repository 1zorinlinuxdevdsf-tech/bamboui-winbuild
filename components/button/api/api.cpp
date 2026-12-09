#include <bamboo/components/button/ButtonApi.hpp>

#include <bamboo/components/button/ButtonSyntax.hpp>

#include <bamboo/components/button/ButtonLogic.hpp>

namespace bamboo::button {

Element build(const ButtonProps& props) {
    const ButtonProps values = logic::resolve(props);

    // One text node owns the whole button: its rect is the click target and the
    // label is painted with the component's alignment/offset.
    Element root = text(values.value);
    syntax::apply(root, values);
    return root;
}

} // namespace bamboo::button
