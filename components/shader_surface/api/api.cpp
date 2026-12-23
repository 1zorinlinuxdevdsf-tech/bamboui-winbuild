#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>

#include "../logic/ShaderSurfaceLogic.hpp"
#include "../syntax/ShaderSurfaceSyntax.hpp"

#include <bamboo/json/json.hpp>

#include <cmath>

namespace bamboo::shadersurface {

Element& attach(Element& element, std::shared_ptr<ShaderSurfaceState> state) {
    if (!element.valid() || !state) return element;
    element.custom_paint(std::move(state));
    return element;
}

Element build(const ShaderSurfaceProps& props,
              std::shared_ptr<ShaderSurfaceState> state) {
    if (!state) state = make_state(props);
    Element root = bamboo::div();
    root.flex();
    syntax::apply_size(root, props);
    syntax::apply_paint(root, props, state);
    if (state && !state->failed()) {
        const float w = props.width > 0.0f ? props.width : kSurfaceDefaultWidth;
        const float h = props.height > 0.0f ? props.height : kSurfaceDefaultHeight;
        root.on_hover_move([state, w, h](float x, float y) {
            state->set_pointer_hint(x / w, y / h, true);
        });
        root.on_hover_enter([state]() { state->set_pointer_hint(0.5f, 0.5f, true); });
        root.on_hover_leave([state]() { state->set_pointer_hint(0.5f, 0.5f, false); });
        root.on_click([state]() {
            float x = 0.5f, y = 0.5f;
            (void)state->pointer_hint(x, y);
            state->click(x, y, 1.0f);
        });
    }
    return root;
}

bool parse_params_json(std::string_view json, ShaderSurfaceProps& out,
                       std::string* error) {
    if (json.empty()) return true;
    json::Parser parser(json);
    std::string parse_error;
    auto root = parser.parse(&parse_error);
    if (!root || root->kind != json::Value::Kind::Object) {
        if (error) *error = "shader_surface params: invalid JSON object: " + parse_error;
        return false;
    }
    for (const auto& [name, value] : root->object) {
        if (value.kind == json::Value::Kind::Number) {
            out.numbers[name] = value.number;
        } else if (value.kind == json::Value::Kind::String) {
            out.colors[name] = value.string;
        } else {
            if (error) *error = "shader_surface params: '" + name + "' must be a number or string";
            return false;
        }
    }
    (void)std::isfinite(0.0f);
    return true;
}

} // namespace bamboo::shadersurface
