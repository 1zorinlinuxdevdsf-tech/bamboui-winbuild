// Media card: raster images and the animated GIF.

#include "cards.hpp"

using namespace bamboo;

namespace text_example {

Element media_card(Ui& ui) {
    const Theme& t = ui.theme();

    // Raster images: one texture per source, any display size. The same
    // scene is shown from PNG, JPEG and WebP to prove format coverage.
    Element gallery = div().flex_col().gap(6.0f).w(pct(100.0f));
    gallery.child(caption(
        ui, t, "ImageContainer · PNG / JPEG / WebP · cover, contain, cover"));
    Element gallery_row = div().flex().gap(6.0f);
    const auto add_image = [&](const char* src, const char* fit, bool square_corners) {
        Props props = Props{}
                          .set("src", src)
                          .set("width", 120.0)
                          .set("height", 140.0)
                          .set("fit", fit)
                          .set("radius", 12.0)
                          .set("background", "#0a0a0a");
        if (square_corners) {
            props.set("radius_tl", 0.0).set("radius_br", 0.0).set("opacity", 0.94);
        }
        gallery_row.child(ui.components().create("imagecontainer", ui, props));
    };
    add_image("assets/images/bamboo-garden.png", "cover", false);
    add_image("assets/images/bamboo-garden.jpg", "contain", false);
    add_image("assets/images/bamboo-garden.webp", "cover", true);
    gallery.child(gallery_row);

    // Animated GIF: same sizing/fit model, but the renderer advances the
    // frame clock and the app only wakes up for the next deadline.
    Element gif = div().flex_col().gap(6.0f).w(pct(100.0f));
    gif.child(caption(ui, t, "GIF Viewer · 24 frames · paneo animado")).child(
        ui.components().create(
            "gifviewer", ui,
            Props{}
                .set("src", "assets/images/bamboo-garden.gif")
                .set("width", kCardInner)
                .set("height", 140.0)
                .set("fit", "cover")
                .set("radius", 14.0)
                .set("background", "#0a0a0a")));

    Element card = card_surface(t);
    card.child(gallery).child(gif);
    return card;
}

} // namespace text_example
