#include <bamboo/components/canvas/CanvasApi.hpp>

#include <bamboo/core/log.hpp>

#include "../logic/CanvasLogic.hpp"
#include "../syntax/CanvasSyntax.hpp"

namespace bamboo::canvas {

Element& attach(Element& element, std::shared_ptr<Canvas2D> canvas) {
    if (!element.valid() || !canvas) return element;
    element.custom_paint(std::move(canvas));
    return element;
}

Element build(const CanvasProps& props) {
    std::shared_ptr<Canvas2D> canvas = props.canvas;
    const CanvasPreset* preset = nullptr;
    if (!canvas) {
        CanvasPresetLibrary& lib = library();
        if (lib.size() == 0) lib.load();
        preset = lib.find(props.preset);
        canvas = std::make_shared<Canvas2D>();
        if (preset) {
            std::string error;
            if (!apply_preset(*canvas, preset->json, &error)) {
                BAMBOO_ERROR("%s", error.c_str());
            }
            if (props.paint_hz >= 0.0f) canvas->set_paint_hz(props.paint_hz);
            else canvas->set_paint_hz(preset->paint_hz);
        } else {
            BAMBOO_ERROR("canvas: unknown preset '%s'", props.preset.c_str());
            canvas->set_fill(Paint::solid(colors::transparent));
        }
    }
    if (props.paint_hz >= 0.0f) canvas->set_paint_hz(props.paint_hz);
    if (props.paused) canvas->set_paused(true);
    Element root = bamboo::div();
    syntax::apply(root, props, preset, canvas);
    return root;
}

} // namespace bamboo::canvas
