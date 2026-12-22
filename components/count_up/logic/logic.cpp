#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <functional>

namespace bamboo::countup {

anim::TimingFunction resolve_easing(std::string_view text) {
    if (text == "easeOut" || text == "out_cubic") return anim::TimingFunction::cubic(0.33f, 1.0f, 0.68f, 1.0f);
    if (text == "ease") return anim::TimingFunction::ease();
    if (text == "linear") return anim::TimingFunction::linear();
    if (text == "expo" || text == "out_expo") return anim::TimingFunction::legacy("out_expo");
    if (text == "spring" || text == "spring_soft") return anim::TimingFunction::spring(0.85f, 2.2f);
    if (text == "smooth" || text == "in_out_sine") return anim::TimingFunction::legacy("in_out_sine");
    if (auto parsed = anim::parse_timing_function(text)) return *parsed;
    return anim::TimingFunction::cubic(0.33f, 1.0f, 0.68f, 1.0f);
}

double sample_count(const CountUpProps& props, float progress) {
    const float u = std::clamp(progress, 0.0f, 1.0f);
    const float eased = resolve_easing(props.easing).evaluate(u);
    return props.from + (props.to - props.from) * double(eased);
}

namespace {
std::string group_digits(const std::string& digits, const std::string& sep) {
    if (sep.empty()) return digits;
    std::string out;
    int count = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (count > 0 && count % 3 == 0) out.insert(0, sep);
        out.insert(0, 1, *it);
        ++count;
    }
    return out;
}
} // namespace

std::string format_count(double value, const CountUpProps& props) {
    double scaled = value;
    std::string compact_suffix;
    if (props.compact) {
        const double absv = std::fabs(value);
        if (absv >= 1e12) { scaled = value / 1e12; compact_suffix = "T"; }
        else if (absv >= 1e9) { scaled = value / 1e9; compact_suffix = "B"; }
        else if (absv >= 1e6) { scaled = value / 1e6; compact_suffix = "M"; }
        else if (absv >= 1e3) { scaled = value / 1e3; compact_suffix = "K"; }
    }
    const int decimals = std::clamp(props.decimals, 0, 8);
    const bool negative = scaled < 0.0 && std::fabs(scaled) >= 0.5 * std::pow(10.0, -decimals);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, std::fabs(scaled));
    std::string text(buf);
    const size_t dot = text.find('.');
    std::string int_part = dot == std::string::npos ? text : text.substr(0, dot);
    std::string frac_part = dot == std::string::npos ? std::string() : text.substr(dot + 1);
    std::string out = props.prefix;
    if (negative) out += "-";
    out += group_digits(int_part, props.separator);
    if (!frac_part.empty()) {
        out += ".";
        out += frac_part;
    }
    out += compact_suffix;
    out += props.suffix;
    return out;
}

void CountUpState::reset(const CountUpProps& props) {
    from = props.from;
    to = props.to;
    duration = std::max(0.0f, props.duration);
    delay = std::max(0.0f, props.delay);
    easing = resolve_easing(props.easing);
    started = false;
    finished = false;
    timer_pending = false;
    start_time = 0.0;
    value.set(props.from);
}

bool CountUpState::advance_seconds(double elapsed, const CountUpProps& props) {
    if (elapsed < double(delay)) {
        value.set(props.from);
        return false;
    }
    const float p = duration > 0.0f ? float((elapsed - double(delay)) / double(duration)) : 1.0f;
    const float u = std::clamp(p, 0.0f, 1.0f);
    const double v = props.from + (props.to - props.from) * double(easing.evaluate(u));
    value.set(v);
    finished = p >= 1.0f;
    return finished;
}

Element build(const CountUpProps& props, Ui* ui) {
    const Theme& th = Theme::current();
    Color color = th.fg;
    if (!props.color.empty()) {
        std::array<float, 4> v{};
        if (shadersurface::resolve_color_text(props.color, v)) {
            color = Color{uint8_t(std::clamp(v[0] * 255.0f + 0.5f, 0.0f, 255.0f)),
                          uint8_t(std::clamp(v[1] * 255.0f + 0.5f, 0.0f, 255.0f)),
                          uint8_t(std::clamp(v[2] * 255.0f + 0.5f, 0.0f, 255.0f)),
                          uint8_t(std::clamp(v[3] * 255.0f + 0.5f, 0.0f, 255.0f))};
        }
    }
    Element el = text("");
    el.text_size(std::max(6.0f, props.size))
        .font_weight(props.bold ? FontWeight::Bold : FontWeight::Regular)
        .text_color(color)
        .text_selectable(false)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    if (props.value >= 0.0) {
        el.text_value(format_count(props.value, props));
        return el;
    }
    if (!ui || !ui->anim().live() || !props.auto_play) {
        el.text_value(format_count(props.to, props));
        return el;
    }
    static std::map<std::string, std::shared_ptr<CountUpState>, std::less<>> states;
    auto& state = states[props.name];
    if (!state) {
        state = std::make_shared<CountUpState>();
        state->reset(props);
    } else if (!state->started) {
        state->reset(props);
    }
    el.text_value(format_count(state->value.get(), props));
    el.bind_text([state, props]() { return format_count(state->value.get(), props); },
                 {&state->value});
    if (!state->started && !state->timer_pending) {
        state->started = true;
        state->start_time = ui->anim().now();
        state->timer_pending = true;
        struct TimerCtx {
            std::shared_ptr<CountUpState> state;
            Ui* ui = nullptr;
            CountUpProps props;
            std::function<void()> tick;
        };
        auto ctx = std::make_shared<TimerCtx>();
        ctx->state = state;
        ctx->ui = ui;
        ctx->props = props;
        const float period = 1.0f / 60.0f;
        ctx->tick = [ctx, period]() {
            if (!ctx->state || ctx->state->finished) {
                ctx->state->timer_pending = false;
                ctx->tick = nullptr;
                return;
            }
            const double elapsed = ctx->ui->anim().now() - ctx->state->start_time;
            const bool done = ctx->state->advance_seconds(elapsed, ctx->props);
            if (done) {
                ctx->state->timer_pending = false;
                ctx->tick = nullptr;
                return;
            }
            if (ctx->tick) ctx->ui->schedule_after(period, ctx->tick);
        };
        ui->schedule_after(period, ctx->tick);
    }
    return el;
}

Element build(const CountUpProps& props, Ui& ui) { return build(props, &ui); }

} // namespace bamboo::countup
