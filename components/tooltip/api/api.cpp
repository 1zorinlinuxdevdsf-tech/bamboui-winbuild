#include <bamboo/components/tooltip/TooltipApi.hpp>

#include <bamboo/components/tooltip/TooltipLogic.hpp>
#include <bamboo/components/tooltip/TooltipSyntax.hpp>
#include <bamboo/core/app.hpp>

#include <cstdint>
#include <memory>
#include <utility>

namespace bamboo::tooltip {

Element build(const TooltipProps& props) {
    const TooltipProps values = logic::resolve(props);

    Element root = div();
    syntax::apply(root, values);

    Element label = text(values.value);
    label.text_size(values.size)
        .font_weight(syntax::weight_from(values.weight))
        .text_align(TextAlign::Center)
        .text_wrap(TextWrap::Wrap);
    root.child(label);

    return root;
}

Props to_props(const TooltipProps& props) {
    Props out;
    out.set("value", props.value);
    out.set("size", double(props.size));
    out.set("weight", props.weight);
    out.set("compact", props.compact);
    out.set("delay", double(props.delay));
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    out.set("padding_x", double(props.padding_x));
    out.set("padding_y", double(props.padding_y));
    out.set("background", props.background);
    out.set("text_color", props.text_color);
    out.set("border", props.border);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("radius", double(props.radius));
    out.set("radius_tl", double(props.radius_tl));
    out.set("radius_tr", double(props.radius_tr));
    out.set("radius_br", double(props.radius_br));
    out.set("radius_bl", double(props.radius_bl));
    shadow::write_props(out, props.shadow);
    return out;
}

void show(Ui& ui, const TooltipProps& props, float x, float y) {
    ui.show_overlay("tooltip", to_props(props), x, y);
}

void attach(Ui& ui, Element target, const TooltipProps& props, float offset_x,
            float offset_y) {
    if (!target.valid()) return;

    struct HoverState {
        bool active = false;
        uint64_t serial = 0;
        uint64_t timer = 0;
    };

    Ui* ui_ptr = &ui;
    TooltipProps tip = props;
    auto hover = std::make_shared<HoverState>();
    target.on_hover_enter([ui_ptr, target, tip, offset_x, offset_y, hover] {
        hover->active = true;
        const uint64_t serial = ++hover->serial;
        if (hover->timer != 0) {
            ui_ptr->cancel_scheduled(hover->timer);
            hover->timer = 0;
        }

        auto open = [ui_ptr, target, tip, offset_x, offset_y, hover, serial] {
            if (!hover->active || hover->serial != serial) return;
            hover->timer = 0;
            const Rect box = target.rect();
            show(*ui_ptr, tip, box.x + offset_x, box.y + box.h + offset_y);
        };

        if (tip.delay > 0.0f) {
            hover->timer = ui_ptr->schedule_after(tip.delay, open);
            // A custom Ui may not implement timers; never lose the tooltip.
            if (hover->timer == 0) open();
        } else {
            open();
        }
    });
    target.on_hover_leave([ui_ptr, hover] {
        hover->active = false;
        ++hover->serial;
        if (hover->timer != 0) {
            ui_ptr->cancel_scheduled(hover->timer);
            hover->timer = 0;
        }
        hide(*ui_ptr);
    });
}

void hide(Ui& ui) { ui.hide_overlay(); }

} // namespace bamboo::tooltip
