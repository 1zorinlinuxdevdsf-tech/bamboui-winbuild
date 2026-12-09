#include <bamboo/components/shapes/ShapesApi.hpp>

#include <bamboo/components/shapes/ShapesLogic.hpp>
#include <bamboo/components/shapes/ShapesSyntax.hpp>

namespace bamboo::shapes {

Element build(const ShapesProps& props) {
    Element root = div();
    syntax::apply(root, logic::resolve(props));
    return root;
}

} // namespace bamboo::shapes
