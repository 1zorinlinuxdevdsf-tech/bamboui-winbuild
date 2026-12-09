#ifndef BAMBOO_EMBEDDED_C_H
#define BAMBOO_EMBEDDED_C_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque handles. No GLFW, no Dawn and no C++ types cross this boundary. */
typedef struct BambooEmbedded BambooEmbedded;
typedef struct BambooUi BambooUi;
typedef struct BambooElement BambooElement;

/* The host supplies a view builder. Return a heap Element from bamboo_element_new(),
   or NULL for an empty view. */
typedef BambooElement* (*BambooBuildFn)(BambooUi* ui, void* userdata);

BambooEmbedded* bamboo_embedded_create(BambooBuildFn build, void* userdata);

/* Renders one frame at w x h into caller memory. RGBA8, premultiplied,
   top-down, 4 bytes per pixel. Returns 1 on success. */
int bamboo_embedded_render(BambooEmbedded* handle, int w, int h,
                           uint8_t* rgba, int* out_stride);

void bamboo_embedded_pointer(BambooEmbedded* handle, float x, float y);
void bamboo_embedded_mouse(BambooEmbedded* handle, int down);
void bamboo_embedded_destroy(BambooEmbedded* handle);

/* Helpers for C hosts that want to build a view without C++ constructors. */
BambooElement* bamboo_element_new(void);
void bamboo_element_set_text(BambooElement* element, BambooUi* ui,
                             const char* value, float size);
void bamboo_element_add_child(BambooElement* parent, BambooElement* child);

#ifdef __cplusplus
}
#endif

#endif
