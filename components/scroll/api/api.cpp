#include <bamboo/components/scroll/ScrollApi.hpp>

#include <bamboo/components/scroll/ScrollSyntax.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cctype>
#include <string_view>

namespace bamboo::scroll {

namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
        value.remove_suffix(1);
    }
    return value;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parse_hex(std::string_view text, Color& out) {
    if (text.size() < 2 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }
    if (text.size() == 3) {
        out = Color{uint8_t(hex_digit(text[0]) * 17), uint8_t(hex_digit(text[1]) * 17),
                    uint8_t(hex_digit(text[2]) * 17), 255};
        return true;
    }
    const auto byte = [&](size_t i) {
        return uint8_t(hex_digit(text[i]) * 16 + hex_digit(text[i + 1]));
    };
    out = Color{byte(0), byte(2), byte(4), text.size() == 8 ? byte(6) : uint8_t(255)};
    return true;
}

Color parse_color(std::string_view text, Color fallback) {
    text = trim(text);
    if (text.empty()) return fallback;
    if (text == "none" || text == "transparent") return colors::transparent;

    const Theme& theme = Theme::current();
    if (text == "bg") return theme.bg;
    if (text == "surface") return theme.surface;
    if (text == "surface_alt") return theme.surface_alt;
    if (text == "fg") return theme.fg;
    if (text == "fg_muted") return theme.fg_muted;
    if (text == "border") return theme.border;
    if (text == "primary") return theme.primary;
    if (text == "primary_fg") return theme.primary_fg;
    if (text == "danger") return theme.danger;
    if (text == "success") return theme.success;

    Color parsed;
    if (parse_hex(text, parsed)) return parsed;
    return fallback;
}

ScrollbarMode mode_from(std::string_view value, ScrollbarMode fallback) {
    if (value == "always") return ScrollbarMode::Always;
    if (value == "hover") return ScrollbarMode::Hover;
    if (value == "hidden" || value == "never" || value == "none") {
        return ScrollbarMode::Hidden;
    }
    if (value == "auto") return ScrollbarMode::Auto;
    return fallback;
}

ScrollbarSide side_from(std::string_view value, ScrollbarSide fallback) {
    if (value == "left") return ScrollbarSide::Left;
    if (value == "right") return ScrollbarSide::Right;
    return fallback;
}

ScrollAxis axis_from(std::string_view value, ScrollAxis fallback) {
    if (value == "horizontal" || value == "x") return ScrollAxis::Horizontal;
    if (value == "both" || value == "xy" || value == "all") return ScrollAxis::Both;
    if (value == "vertical" || value == "y") return ScrollAxis::Vertical;
    return fallback;
}

} // namespace

void apply(Element& el, const ScrollProps& props) {
    ScrollOptions options;
    options.enabled = props.enabled;
    options.mode = props.mode;
    options.side = props.side;
    options.axis = props.axis;
    options.width = std::max(1.0f, props.width);
    options.hover_width = std::max(options.width, props.hover_width);
    options.inset = std::max(0.0f, props.inset);
    options.radius = props.radius;
    options.min_thumb = std::max(1.0f, props.min_thumb);
    options.reserve_space = props.reserve_space;
    options.auto_bottom = props.auto_bottom;
    options.thumb_color = props.thumb_color;
    options.track_color = props.track_color;

    el.scroll_options(options);
    if (!props.key.empty()) el.scroll_key(props.key);

    if (props.viewport_width > 0.0f) el.w(px(props.viewport_width));
    if (props.viewport_height > 0.0f) el.h(px(props.viewport_height));
    if (props.padding > 0.0f) el.p(props.padding);
    if (props.gap > 0.0f) el.gap(props.gap);
}

Element build(const ScrollProps& props) {
    Element root = div().flex_col().shrink(0.0f);
    syntax::apply(root, props);
    return root;
}

ScrollProps from_props(const Props& props, ScrollProps fallback) {
    ScrollProps out = fallback;
    out.enabled = props.boolean("scroll", out.enabled);

    std::string mode = props.string("scrollbar", "auto");
    std::string side = props.string("scrollbar_side", "right");
    for (char& c : mode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : side) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.mode = mode_from(mode, out.mode);
    out.side = side_from(side, out.side);

    std::string axis = props.string("scroll_axis", "vertical");
    for (char& c : axis) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.axis = axis_from(axis, out.axis);
    // `scroll_horizontal` is the shorthand for "keep vertical, add sideways".
    if (props.boolean("scroll_horizontal", false) && out.axis == ScrollAxis::Vertical) {
        out.axis = ScrollAxis::Both;
    }

    out.width = static_cast<float>(props.number("scrollbar_width", out.width));
    out.hover_width =
        static_cast<float>(props.number("scrollbar_hover_width", out.hover_width));
    out.inset = static_cast<float>(props.number("scrollbar_inset", out.inset));
    out.radius = static_cast<float>(props.number("scrollbar_radius", out.radius));
    out.min_thumb =
        static_cast<float>(props.number("scrollbar_min_thumb", out.min_thumb));
    out.reserve_space = props.boolean("scrollbar_reserve", out.reserve_space);
    out.auto_bottom = props.boolean("scroll_auto_bottom", out.auto_bottom);
    out.thumb_color =
        parse_color(props.string("scrollbar_color", ""), out.thumb_color);
    out.track_color =
        parse_color(props.string("scrollbar_track_color", ""), out.track_color);
    out.key = props.string("scroll_key", out.key);

    out.viewport_width =
        static_cast<float>(props.number("width", out.viewport_width));
    out.viewport_height =
        static_cast<float>(props.number("height", out.viewport_height));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    return out;
}

} // namespace bamboo::scroll
