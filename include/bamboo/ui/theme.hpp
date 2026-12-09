#pragma once
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/style.hpp>

namespace bamboo {

// Design tokens. Components never hardcode colors: they read from the theme.
// Values are OKLCH-derived so light/dark stay perceptually balanced.
struct Theme {
    Color bg{};
    Color surface{};
    Color surface_alt{};
    Color fg{};
    Color fg_muted{};
    Color border{};
    Color primary{};
    Color primary_fg{};
    Color danger{};
    Color success{};

    float radius_xs = 4.0f;
    float radius_sm = 6.0f;
    float radius_md = 10.0f;
    float radius_lg = 14.0f;
    float radius_xl = 20.0f;
    // Panel chrome radius (layout slots). Defaults to the md step, matching
    // what panels were hardcoded to before themes carried their own radius.
    float radius_panel = 10.0f;
    // Input-field radius (text fields, selects): themes carry it as
    // radius.input, distinct from the md step used by panels and buttons.
    float radius_input = 10.0f;

    float font_size = 15.0f;
    float line_height = 1.35f;
    float space = 4.0f;

    // Shadows. One color per theme; the presets only pick a blur and an offset,
    // so a component never carries a shadow color of its own.
    Color shadow_color{};
    float shadow_blur_sm = 6.0f;
    float shadow_blur_md = 14.0f;
    float shadow_blur_lg = 24.0f;
    float shadow_dy_sm = 2.0f;
    float shadow_dy_md = 6.0f;
    float shadow_dy_lg = 10.0f;

    static Theme dark();
    static Theme light();

    static Theme& current();
    static void set(const Theme& theme);
};

// Tailwind-ish spacing scale: space_4() == 16 logical px.
inline float space(int step) { return float(step) * 4.0f; }

} // namespace bamboo
