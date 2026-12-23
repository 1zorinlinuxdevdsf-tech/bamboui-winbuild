#include <bamboo/component/entry.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
namespace {
using namespace bamboo;
Element build_count_up(Ui& ui, const Props& p) {
    countup::CountUpProps props;
    props.name = p.string("name", props.name);
    props.from = p.number("from", props.from);
    props.to = p.number("to", props.to);
    props.value = p.number("value", props.value);
    props.duration = float(p.number("duration", props.duration));
    props.delay = float(p.number("delay", props.delay));
    props.easing = p.string("easing", props.easing);
    props.prefix = p.string("prefix", props.prefix);
    props.suffix = p.string("suffix", props.suffix);
    props.separator = p.string("separator", props.separator);
    props.decimals = int(p.number("decimals", props.decimals));
    props.compact = p.boolean("compact", props.compact);
    props.size = float(p.number("size", props.size));
    props.bold = p.boolean("bold", props.bold);
    props.color = p.string("color", props.color);
    props.auto_play = p.boolean("auto_play", props.auto_play);
    return countup::build(props, ui);
}
}
BAMBOO_COMPONENT_ENTRY(count_up, build_count_up)
