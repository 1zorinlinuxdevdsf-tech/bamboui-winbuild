#include <bamboo/component/entry.hpp>
#include <bamboo/components/effects/EffectsLogic.hpp>
#include <bamboo/components/effects/EffectsSyntax.hpp>

namespace {

using namespace bamboo;

Element build_effects(Ui& ui, const Props& props) {
    (void)ui;
    const effects::EffectProps values = effects::logic::resolve(effects::syntax::from_props(props));
    Element root = div();
    effects::syntax::apply(root, values);
    return root;
}

} // namespace

BAMBOO_COMPONENT_ENTRY(effects, build_effects)
