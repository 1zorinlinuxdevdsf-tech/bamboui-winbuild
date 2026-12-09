// Shared chrome for every card in this window. It lives in its own file so a
// card edit does not drag the shared look through the compiler.

#include "cards.hpp"

using namespace bamboo;

namespace text_example {

Element card_surface(const Theme& theme) {
    return div()
        .flex_col()
        .gap(10.0f)
        .w(px(kCardWidth))
        .p(12.0f)
        .bg(theme.surface)
        .rounded(12.0f);
}

Element caption(Ui& ui, const Theme& theme, const char* value) {
    Element node = ui.components().create(
        "text", ui, Props{}.set("value", value).set("size", 11.0));
    node.text_color(theme.fg_muted);
    return node;
}

} // namespace text_example
