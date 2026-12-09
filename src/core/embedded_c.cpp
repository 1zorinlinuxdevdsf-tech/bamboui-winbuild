#include <bamboo/embedded_c.h>

#include <bamboo/bamboo.hpp>
#include <bamboo/core/embedded.hpp>

#include <cstring>
#include <memory>
#include <string>

namespace {

struct EmbeddedHandle {
    std::unique_ptr<bamboo::Embedded> impl;
};

bamboo::Ui* asUi(BambooUi* ui) {
    return reinterpret_cast<bamboo::Ui*>(ui);
}

bamboo::Element* asElement(BambooElement* element) {
    return reinterpret_cast<bamboo::Element*>(element);
}

EmbeddedHandle* handleOf(BambooEmbedded* handle) {
    return reinterpret_cast<EmbeddedHandle*>(handle);
}

} // namespace

extern "C" {

BambooEmbedded* bamboo_embedded_create(BambooBuildFn build, void* userdata) {
    if (!build) return nullptr;

    auto fn = [build, userdata](bamboo::Ui& ui) {
        BambooElement* raw = build(reinterpret_cast<BambooUi*>(&ui), userdata);
        if (!raw) return bamboo::Element{};
        bamboo::Element result = *asElement(raw);
        delete asElement(raw);
        return result;
    };

    auto embedded = bamboo::Embedded::offscreen(bamboo::Theme::dark(), fn);
    if (!embedded) return nullptr;
    return reinterpret_cast<BambooEmbedded*>(new EmbeddedHandle{std::move(embedded)});
}

int bamboo_embedded_render(BambooEmbedded* handle, int w, int h,
                           uint8_t* rgba, int* out_stride) {
    if (!handle || !rgba || w <= 0 || h <= 0) return 0;
    const std::vector<uint8_t> pixels = handleOf(handle)->impl->render(w, h);
    if (pixels.empty()) return 0;
    std::memcpy(rgba, pixels.data(), pixels.size());
    if (out_stride) *out_stride = w * 4;
    return 1;
}

void bamboo_embedded_pointer(BambooEmbedded* handle, float x, float y) {
    if (handle) handleOf(handle)->impl->set_pointer(x, y);
}

void bamboo_embedded_mouse(BambooEmbedded* handle, int down) {
    if (handle) handleOf(handle)->impl->set_mouse_down(down != 0);
}

void bamboo_embedded_destroy(BambooEmbedded* handle) {
    delete handleOf(handle);
}

BambooElement* bamboo_element_new(void) {
    return reinterpret_cast<BambooElement*>(new bamboo::Element());
}

void bamboo_element_set_text(BambooElement* element, BambooUi* ui,
                             const char* value, float size) {
    if (!element || !ui || !value) return;
    *asElement(element) = asUi(ui)->components().create(
        "text", *asUi(ui),
        bamboo::Props{}.set("value", std::string(value)).set("size", size));
}

void bamboo_element_add_child(BambooElement* parent, BambooElement* child) {
    if (!parent || !child) return;
    asElement(parent)->child(*asElement(child));
}

} // extern "C"
