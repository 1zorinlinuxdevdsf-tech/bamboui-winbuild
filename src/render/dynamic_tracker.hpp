#pragma once
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/paint_visibility.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace bamboo::render {

// One visible DynamicTexture observed during a frame. The renderer only
// switches to a direct full-frame present when this set changes (generation,
// size, or visible appearance/disappearance); static and off-screen dynamic
// textures keep the partial/retained path.
struct VisibleDynamicTexture {
    std::string key;
    uint64_t generation = 0;
    int width = 0;
    int height = 0;
};

// Fills next with the visible dynamic textures of frame and returns true when
// anything changed relative to prev. Swaps prev/next; buffers keep capacity so
// steady-state frames do not allocate.
[[nodiscard]] inline bool update_visible_dynamic(
    const Frame& frame, std::vector<VisibleDynamicTexture>& prev,
    std::vector<VisibleDynamicTexture>& next) {
    next.clear();
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const Node& n = frame.node(id);
        if (!n.image_rgba) continue;
        if (!paint::node_paint_visible(frame, id)) continue;
        VisibleDynamicTexture stamp;
        if (!n.image_key.empty()) stamp.key = n.image_key;
        else if (!n.key.empty()) stamp.key = n.key;
        else {
            stamp.key = "node#";
            stamp.key += std::to_string(id);
        }
        stamp.generation = n.image_generation;
        stamp.width = n.image_rgba_width;
        stamp.height = n.image_rgba_height;
        next.push_back(std::move(stamp));
    }
    bool changed = prev.size() != next.size();
    if (!changed) {
        for (const VisibleDynamicTexture& cur : next) {
            bool found = false;
            for (const VisibleDynamicTexture& old : prev) {
                if (old.key != cur.key) continue;
                found = old.generation == cur.generation && old.width == cur.width &&
                        old.height == cur.height;
                break;
            }
            if (!found) {
                changed = true;
                break;
            }
        }
    }
    std::swap(prev, next);
    return changed;
}

} // namespace bamboo::render
