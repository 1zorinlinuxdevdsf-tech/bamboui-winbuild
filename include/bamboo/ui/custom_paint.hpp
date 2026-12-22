#pragma once
// Generic hook for GPU-painted nodes (shader surfaces, Canvas2D, Scene3D).
// The core stores one shared source per Node and never names a concrete
// provider: components own the data, the renderer dispatches on `kind()`.

#include <cstdint>
#include <string>

namespace bamboo {

enum class CustomPaintKind : uint8_t { ShaderSurface, Canvas2D, Scene3D };

class CustomPaintSource {
public:
    virtual ~CustomPaintSource() = default;
    [[nodiscard]] virtual CustomPaintKind kind() const = 0;
    // Changes whenever the rendered pixels/content would change at `now`.
    // Animated sources fold a quantized paint_hz tick here so the retained
    // damage snapshot repaints only this node's rect.
    [[nodiscard]] virtual uint64_t content_signature(double now_seconds) const = 0;
    [[nodiscard]] virtual float paint_hz() const = 0;
    [[nodiscard]] virtual bool animated() const = 0;
    // Called once when the node is painted (before its pixels are produced).
    // Canvas2D uses it for paint_hz frame callbacks; the method is const so
    // the source can keep mutable CPU state behind a shared_ptr<const>.
    virtual void prepare(double now_seconds) const { (void)now_seconds; }
    [[nodiscard]] virtual bool uses_pointer() const { return false; }
    [[nodiscard]] virtual bool failed() const { return false; }
    [[nodiscard]] virtual const std::string& error() const {
        static const std::string empty;
        return empty;
    }
};

} // namespace bamboo
