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

namespace {
constexpr std::string_view kEasingOutCubic = "out_cubic";
constexpr std::string_view kEasingEaseOut = "easeOut";
constexpr std::string_view kEasingEase = "ease";
constexpr std::string_view kEasingLinear = "linear";
constexpr std::string_view kEasingOutExpo = "out_expo";
constexpr std::string_view kEasingExpo = "expo";
constexpr std::string_view kEasingSpring = "spring";
constexpr std::string_view kEasingSpringSoft = "spring_soft";
constexpr std::string_view kEasingInOutSine = "in_out_sine";
constexpr std::string_view kEasingSmooth = "smooth";
constexpr std::string_view kCompactUnits[] = {"K", "M", "B", "T"};
constexpr double kCompactThresholds[] = {1e3, 1e6, 1e9, 1e12};
constexpr int kMinDecimals = 0;
constexpr int kMaxDecimals = 8;
constexpr int kNumberBufferSize = 64;
constexpr int kGroupingDigits = 3;
constexpr float kMinTextSize = 6.0f;
constexpr float kCountUpTickSeconds = 1.0f / 60.0f;
constexpr float kOutCubicX1 = 0.33f;
constexpr float kOutCubicY1 = 1.0f;
constexpr float kOutCubicX2 = 0.68f;
constexpr float kOutCubicY2 = 1.0f;
constexpr float kSpringStiffness = 0.85f;
constexpr float kSpringDamping = 2.2f;

anim::TimingFunction out_cubic() {
    return anim::TimingFunction::cubic(kOutCubicX1, kOutCubicY1, kOutCubicX2, kOutCubicY2);
}
} // namespace

anim::TimingFunction resolve_easing(std::string_view text) {
    if (text == kEasingEaseOut || text == kEasingOutCubic) return out_cubic();
    if (text == kEasingEase) return anim::TimingFunction::ease();
    if (text == kEasingLinear) return anim::TimingFunction::linear();
    if (text == kEasingExpo || text == kEasingOutExpo)
        return anim::TimingFunction::legacy(std::string(kEasingOutExpo));
    if (text == kEasingSpring || text == kEasingSpringSoft)
        return anim::TimingFunction::spring(kSpringStiffness, kSpringDamping);
    if (text == kEasingSmooth || text == kEasingInOutSine)
        return anim::TimingFunction::legacy(std::string(kEasingInOutSine));
    if (auto parsed = anim::parse_timing_function(text)) return *parsed;
    return out_cubic();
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
        if (count > 0 && count % kGroupingDigits == 0) out.insert(0, sep);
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
        for (int i = 3; i >= 0; --i) {
            if (absv >= kCompactThresholds[i]) {
                scaled = value / kCompactThresholds[i];
                compact_suffix = std::string(kCompactUnits[i]);
                break;
            }
        }
    }
    const int decimals = std::clamp(props.decimals, kMinDecimals, kMaxDecimals);
    const bool negative = scaled < 0.0 && std::fabs(scaled) >= 0.5 * std::pow(10.0, -decimals);
    char buf[kNumberBufferSize];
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
    const Color color = shadersurface::resolve_color(props.color, th.fg);
    Element el = text("");
    el.text_size(std::max(kMinTextSize, props.size))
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
        const float period = kCountUpTickSeconds;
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
