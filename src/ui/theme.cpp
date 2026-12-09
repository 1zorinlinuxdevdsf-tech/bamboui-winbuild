#include <bamboo/ui/theme.hpp>

namespace bamboo {

namespace {
Theme g_theme = Theme::dark();
}

Theme Theme::dark() {
    Theme t;
    // Neutral greys: chroma 0, so no hue leaks a blue/violet cast into the UI.
    t.bg = oklch(0.18f, 0.0f, 0.0f);
    t.surface = oklch(0.235f, 0.0f, 0.0f);
    t.surface_alt = oklch(0.28f, 0.0f, 0.0f);
    t.fg = oklch(0.97f, 0.0f, 0.0f);
    t.fg_muted = oklch(0.70f, 0.0f, 0.0f);
    t.border = oklch(0.32f, 0.0f, 0.0f);
    t.primary = oklch(0.68f, 0.17f, 152.0f); // bamboo green
    t.primary_fg = oklch(0.16f, 0.02f, 152.0f);
    t.danger = oklch(0.65f, 0.20f, 25.0f);
    t.success = oklch(0.72f, 0.16f, 150.0f);
    t.shadow_color = rgba(0x000000, 110);
    return t;
}

Theme Theme::light() {
    Theme t;
    t.bg = oklch(0.985f, 0.0f, 0.0f);
    t.surface = oklch(1.0f, 0.0f, 0.0f);
    t.surface_alt = oklch(0.96f, 0.0f, 0.0f);
    t.fg = oklch(0.22f, 0.0f, 0.0f);
    t.fg_muted = oklch(0.50f, 0.0f, 0.0f);
    t.border = oklch(0.88f, 0.0f, 0.0f);
    t.primary = oklch(0.55f, 0.16f, 152.0f);
    t.primary_fg = oklch(0.99f, 0.002f, 152.0f);
    t.danger = oklch(0.58f, 0.20f, 25.0f);
    t.success = oklch(0.60f, 0.15f, 150.0f);
    // Much lighter: premultiplied black at 110 reads dirty over white.
    t.shadow_color = rgba(0x000000, 45);
    return t;
}

Theme& Theme::current() { return g_theme; }

void Theme::set(const Theme& theme) { g_theme = theme; }

} // namespace bamboo
