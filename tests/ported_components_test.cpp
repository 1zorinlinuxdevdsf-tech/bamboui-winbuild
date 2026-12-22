// Five ported open-source components (React Bits, MIT + Commons Clause v1.0):
// manifests/licensing attribution, registry defaults + animation bindings,
// deterministic state/logic and typed component builders.

#include <bamboo/anim/anim.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/components/aurora/AuroraApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

namespace {
int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
bool same_color(bamboo::Color a, bamboo::Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

class TestUi : public bamboo::Ui {
public:
    TestUi() : m_theme(bamboo::Theme::dark()) {}
    bamboo::Theme& theme() override { return m_theme; }
    bamboo::ComponentRegistry& components() override { return m_registry; }
    float scale() const override { return 1.0f; }
    float width() const override { return 1280.0f; }
    float height() const override { return 800.0f; }
    void request_repaint() override {}
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}

private:
    bamboo::Theme m_theme;
    bamboo::ComponentRegistry m_registry;
};
} // namespace

int main() {
    using namespace bamboo;

    Frame frame;
    frame.begin(1280.0f, 800.0f, 1);
    detail::set_frame(&frame);
    Theme::set(Theme::dark());

    TestUi ui;
    ComponentRegistry& reg = ui.components();
    load_components(reg);

    // Manifest presence + licensing attribution in the data files.
    const std::string root = BAMBOO_SOURCE_DIR;
    for (const char* id : {"aurora", "tilted_card", "shiny_text", "count_up", "spotlight_card"}) {
        check(reg.has(id), "ported component registered");
        const Manifest* man = reg.manifest(id);
        check(man != nullptr, "ported component has a manifest");
        const std::string json = read_file(root + "/components/" + id + "/data/component.json");
        check(json.find("reactbits.dev") != std::string::npos,
              "manifest cites reactbits.dev source URL");
        check(json.find("Commons Clause") != std::string::npos,
              "manifest carries MIT + Commons Clause license");
        check(json.find("David Haz") != std::string::npos,
              "manifest carries David Haz attribution");
    }
    check(reg.animation("shiny_text", "loop") == "shiny_text/loop/shine",
          "shiny_text manifest binds its CSS shine loop");
    check(reg.animation("spotlight_card", "click") == "global/css/ripple_expand",
          "spotlight_card binds click ripple clip");
    check(reg.animation("aurora", "enter") == "global/enter/fade_up",
          "aurora binds enter clip");

    // New clip parses and targets shiny_text.
    {
        Anim anim;
        anim.attach(reg);
        anim.reload();
        const anim::Clip* clip = anim.clip("shiny_text/loop/shine");
        check(clip != nullptr && clip->is_css(), "shiny_text/loop/shine CSS clip exists");
        if (clip) {
            check(clip->allows("shiny_text") && !clip->allows("button"),
                  "clip scope/target enforced");
        }
    }

    // ── Aurora ────────────────────────────────────────────────────────────
    {
        Props props;
        props.set("width", 300.0).set("height", 160.0).set("speed", 1.25);
        Element el = reg.create("aurora", ui, props);
        check(el.valid(), "aurora registry create");
        const Node& n = frame.node(el.id());
        check(n.custom_paint && n.custom_paint->kind() == CustomPaintKind::ShaderSurface,
              "aurora attaches a ShaderSurface source");
        check(n.style.width.value == 300.0f && n.style.height.value == 160.0f,
              "aurora props reach Style size");
        Element typed = aurora::build(aurora::AuroraProps{});
        check(frame.node(typed.id()).custom_paint != nullptr, "aurora typed build");
        const Node& tn = frame.node(typed.id());
        const auto& ts = static_cast<const shadersurface::ShaderSurfaceState&>(*tn.custom_paint);
        const shadersurface::ShaderSurfaceManifest* preset =
            shadersurface::library().find("aurora");
        check(!ts.failed() && preset != nullptr && ts.params() == preset->default_params,
              "empty Aurora color props inherit the preset manifest defaults");
    }

    // ── ShinyText ─────────────────────────────────────────────────────────
    {
        Props props;
        props.set("text", "BamboUI").set("size", 20.0);
        Element el = reg.create("shiny_text", ui, props);
        check(el.valid(), "shiny_text registry create");
        const Node& n = frame.node(el.id());
        check(n.kind == NodeKind::Text && n.text == "BamboUI", "shiny_text builds a Text node");
        check(n.style.text_gradient && n.style.gradient.enabled &&
                  n.style.gradient.stop_count == 4,
              "shiny_text sets a 4-stop text gradient");
        check(n.style.text_color.a == 0, "shiny_text makes text_color transparent");
        check(same_color(n.style.gradient.stops[0].color, rgb(0xb5b5b5)) &&
                  same_color(n.style.gradient.stops[1].color, rgb(0xffffff)),
              "shiny_text registry uses manifest color defaults");
        Element static_el = shinytext::build(shinytext::ShinyTextProps{.animated = false});
        const Node& sn = frame.node(static_el.id());
        check(!sn.style.text_gradient && sn.style.text_color.visible() &&
                  same_color(sn.style.text_color, Theme::current().fg_muted),
              "shiny_text static mode resolves empty color through theme.fg_muted");
        const Gradient tg = shinytext::initial_gradient(shinytext::ShinyTextProps{});
        check(same_color(tg.stops[0].color, Theme::current().fg_muted) &&
                  same_color(tg.stops[1].color, Theme::current().fg),
              "shiny_text initial_gradient resolves empty colors through theme tokens");
    }

    // ── TiltedCard ────────────────────────────────────────────────────────
    {
        tiltedcard::TiltedCardProps props;
        props.width = 260.0f;
        props.height = 160.0f;
        props.max_tilt = 14.0f;
        auto built = tiltedcard::build_with_state(props);
        check(built.element.valid() && built.state != nullptr, "tilted_card typed build");
        built.state->move(260.0f, 0.0f, 260.0f, 160.0f);
        check(near(built.state->rotate_x.get(), 14.0f) &&
                  near(built.state->rotate_y.get(), -14.0f),
              "tilted_card pointer corner maps to max tilt");
        check(near(built.state->scale.get(), 1.04f) &&
                  near(built.state->glare.get(), 1.0f),
              "tilted_card hover lifts scale/glare");
        Style glare_style;
        tiltedcard::logic::apply_glare_style(glare_style, props, *built.state);
        check(glare_style.gradient.enabled &&
                  glare_style.gradient.stops[0].color.r == Theme::current().fg.r &&
                  glare_style.gradient.stops[0].color.g == Theme::current().fg.g &&
                  glare_style.gradient.stops[0].color.b == Theme::current().fg.b,
              "tilted_card empty glare_color resolves through theme.fg");
        built.state->leave();
        check(near(built.state->rotate_x.get(), 0.0f) &&
                  near(built.state->scale.get(), 1.0f) &&
                  near(built.state->glare.get(), 0.0f),
              "tilted_card leave resets tilt");
        Element reg_el = reg.create("tilted_card", ui, Props{}.set("title", "T"));
        check(reg_el.valid(), "tilted_card registry create");
    }

    // ── SpotlightCard ─────────────────────────────────────────────────────
    {
        spotlightcard::SpotlightCardProps props;
        props.width = 240.0f;
        props.height = 140.0f;
        auto built = spotlightcard::build_with_state(props);
        check(built.element.valid() && built.state != nullptr, "spotlight_card typed build");
        built.state->move(30.0f, 40.0f, 240.0f, 140.0f);
        check(near(built.state->px.get(), 30.0f) && near(built.state->py.get(), 40.0f) &&
                  near(built.state->presence.get(), 1.0f),
              "spotlight_card state follows pointer");
        Gradient g = spotlightcard::logic::light_gradient(
            30.0f, 40.0f, 240.0f, 140.0f, 160.0f, 0.2f, rgb(0xffffff), 1.0f);
        check(g.enabled && g.kind == GradientKind::Radial &&
                  near(g.radial_cx, 12.5f, 0.2f) && g.stops[0].color.a > 0,
              "spotlight_card computes radial light gradient");
        built.state->leave();
        check(near(built.state->presence.get(), 0.0f), "spotlight_card leave fades light");
        Element reg_el = reg.create("spotlight_card", ui, Props{}.set("title", "S"));
        check(reg_el.valid(), "spotlight_card registry create");
    }

    // ── CountUp ───────────────────────────────────────────────────────────
    {
        countup::CountUpProps props;
        props.from = 0;
        props.to = 100;
        props.easing = "linear";
        props.decimals = 0;
        props.separator = ",";
        check(near(float(countup::sample_count(props, 0.5f)), 50.0f),
              "count_up linear midpoint value");
        props.easing = "out_cubic";
        check(countup::sample_count(props, 0.5f) > 50.0,
              "count_up easing changes midpoint");
        props.separator = ",";
        props.decimals = 1;
        props.prefix = "$";
        check(countup::format_count(1234567.8, props) == "$1,234,567.8",
              "count_up formats prefix/grouping/decimals");
        props.prefix.clear();
        props.compact = true;
        props.decimals = 1;
        check(countup::format_count(1500.0, props) == "1.5K",
              "count_up compact formatting");
        props.compact = false;
        props.decimals = 0;
        countup::CountUpState state;
        props.easing = "linear";
        state.reset(props);
        check(!state.advance_seconds(0.05, props), "count_up respects delay");
        check(state.advance_seconds(2.0, props) && near(float(state.value.get()), 100.0f),
              "count_up advances to final value");
        Element el = reg.create("count_up", ui, Props{}.set("value", 42.0).set("auto_play", false));
        check(el.valid() && frame.node(el.id()).text == "42",
              "count_up fixed value prop renders formatted text");
    }

    detail::set_frame(nullptr);
    if (g_failures == 0) {
        std::printf("ported components tests: all checks passed\n");
        return 0;
    }
    std::printf("ported components tests: %d failure(s)\n", g_failures);
    return 1;
}
