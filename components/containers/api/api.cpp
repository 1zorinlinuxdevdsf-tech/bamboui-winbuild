#include <bamboo/components/containers/ContainersApi.hpp>

#include <bamboo/components/containers/ContainersLogic.hpp>
#include <bamboo/components/containers/ContainersSyntax.hpp>

namespace bamboo::containers {

Element build(const ContainersProps& props) {
    Element root = div();
    syntax::apply(root, logic::resolve(props));
    return root;
}

} // namespace bamboo::containers
