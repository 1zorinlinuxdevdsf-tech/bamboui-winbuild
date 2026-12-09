// Discord example · app entry
//
// Window, theme and view selection only. The UI itself lives in view.cpp and
// in one file per column.

#include <bamboo/bamboo.hpp>

#include "ui.hpp"

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Discord · BamboUI";
    options.width = 1280;
    options.height = 800;
    return options;
}

Theme bamboo_app_theme() {
    // Discord's dark palette, applied through the same tokens every component
    // reads. The panels use these values directly, so a theme change here is
    // reflected without touching the layout.
    Theme theme = Theme::dark();
    theme.bg = discord_example::dc::kChat;
    theme.surface = discord_example::dc::kPanel;
    theme.surface_alt = discord_example::dc::kRail;
    theme.fg = discord_example::dc::kText;
    theme.fg_muted = discord_example::dc::kMuted;
    theme.border = discord_example::dc::kBorder;
    theme.primary = discord_example::dc::kBlurple;
    theme.primary_fg = colors::white;
    theme.danger = discord_example::dc::kRed;
    theme.success = discord_example::dc::kGreen;
    theme.shadow_color = rgba(0x000000, 120);
    return theme;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(),
                    discord_example::build_discord);
}
