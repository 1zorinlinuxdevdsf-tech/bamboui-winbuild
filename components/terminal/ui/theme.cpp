#include <bamboo/components/terminal/TerminalTypes.hpp>

namespace bamboo::terminal {

Palette Palette::from_theme(const Theme& theme) {
    Palette palette;
    // A standard dark ANSI palette; only the default fg/bg/cursor and the
    // selection follow the app theme, so a host theme never loses contrast in
    // the 16 classic slots.
    palette.ansi = {rgb(0x1B1B1F), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                    rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xD7DAE0),
                    rgb(0x5C6370), rgb(0xE06C75), rgb(0x98C379), rgb(0xE5C07B),
                    rgb(0x61AFEF), rgb(0xC678DD), rgb(0x56B6C2), rgb(0xFFFFFF)};
    palette.fg = theme.fg;
    palette.bg = theme.bg;
    palette.cursor = theme.primary.visible() ? theme.primary : theme.fg;
    palette.selection = with_alpha(theme.primary.visible() ? theme.primary : theme.fg, 0.30f);
    return palette;
}

} // namespace bamboo::terminal
