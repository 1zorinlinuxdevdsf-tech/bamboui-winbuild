// BamboUI · rounded-rect pipeline
// One instanced draw for every rect: fill, per-corner radius, border,
// analytic shadow, analytic anti-aliasing and a per-instance clip rect.
// No MSAA, no blur passes.
//
// The same instance can describe a line at any angle, a regular polygon or an
// ellipse: shape.x picks the signed-distance function, so those cost exactly
// what a rounded rect costs.

struct Globals {
    resolution: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> globals: Globals;

struct Instance {
    rect: vec4<f32>,          // x, y, w, h (logical px)
    color: vec4<f32>,         // premultiplied
    border_color: vec4<f32>,  // premultiplied
    radius: vec4<f32>,        // tl, tr, br, bl
    params: vec4<f32>,        // border_width, superellipse, gradient, p1;
                              // shadow kind: geometry clip x, y, w, h (w = 0 none)
    shadow: vec4<f32>,        // blur, spread, spread_x, spread_y
    shadow2: vec4<f32>,       // dx, dy, intensity, opacity
    shadow_color: vec4<f32>,  // premultiplied
    clip: vec4<f32>,          // x, y, w, h; w/h <= 0 means no clip
    shape: vec4<f32>,         // kind (0 rect, 1 line, 2 polygon, 3 ellipse,
                              // 4 shadow, 5 underline), half line width,
                              // angle (rad), polygon sides / underline pattern
    grad_from: vec4<f32>,     // premultiplied gradient start
    grad_to: vec4<f32>,       // premultiplied gradient end
    grad_axis: vec4<f32>,     // xy fill axis, zw border-gradient axis
};

@group(0) @binding(1) var<storage, read> instances: array<Instance>;

// Everything the fragment shader needs rides in flat varyings: the provoking
// vertex hands the instance fields over once, so a fragment never reloads the
// storage buffer. `world` is the only interpolated value.
struct VSOut {
    @builtin(position) position: vec4<f32>,
    @location(0) world: vec2<f32>,
    @location(1) @interpolate(flat) rect: vec4<f32>,
    @location(2) @interpolate(flat) color: vec4<f32>,
    @location(3) @interpolate(flat) border_color: vec4<f32>,
    @location(4) @interpolate(flat) radius: vec4<f32>,
    @location(5) @interpolate(flat) params: vec4<f32>,
    @location(6) @interpolate(flat) shadow: vec4<f32>,
    @location(7) @interpolate(flat) shadow2: vec4<f32>,
    @location(8) @interpolate(flat) shadow_color: vec4<f32>,
    @location(9) @interpolate(flat) shapev: vec4<f32>,
    // 1 for a plain opaque rectangle: no SDF, no AA fringe, no blending.
    @location(10) @interpolate(flat) simple: u32,
    @location(11) @interpolate(flat) grad_from: vec4<f32>,
    @location(12) @interpolate(flat) grad_to: vec4<f32>,
    @location(13) @interpolate(flat) grad_axis: vec4<f32>,
};

const QUAD: array<vec2<f32>, 6> = array<vec2<f32>, 6>(
    vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0), vec2<f32>(0.0, 1.0),
    vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0), vec2<f32>(0.0, 1.0),
);

// A plain opaque rectangle needs no antialiasing: its edges are axis aligned
// and its quad can be exactly its box. That is the case the fragment shader
// answers with the raw colour, and the one the renderer routes to the opaque
// pipeline where the blend unit is switched off.
fn is_simple(inst: Instance) -> bool {
    return inst.shape.x <= 0.5 &&
           inst.params.x <= 0.0 &&
           inst.params.z <= 0.0 &&
           inst.color.a >= 0.999 &&
           max(max(inst.radius.x, inst.radius.y),
               max(inst.radius.z, inst.radius.w)) <= 0.0;
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32,
           @builtin(instance_index) iid: u32) -> VSOut {
    let inst = instances[iid];
    let simple = is_simple(inst);

    // Expand the quad so the blur falloff and the AA fringe fit inside. The
    // shadow data is zero on every other kind, so this is the old pad there.
    // The silhouette grows by the widest axis and moves by dx/dy. A simple
    // rect keeps its exact box: there is no fringe to make room for.
    let gx = inst.shadow.y + inst.shadow.z;
    let gy = inst.shadow.y + inst.shadow.w;
    let grow = max(max(gx, gy), 0.0);
    let pad = select(0.0,
                     2.0 + inst.shadow.x + abs(inst.shadow2.x) +
                         abs(inst.shadow2.y) + grow,
                     !simple);
    var origin = vec2<f32>(inst.rect.x - pad, inst.rect.y - pad);
    var size = vec2<f32>(inst.rect.z + pad * 2.0, inst.rect.w + pad * 2.0);

    // Clip by shrinking the geometry to the visible rect, not by discarding
    // fragments: an offscreen row ends up with no rasterised area at all, and
    // the fragment shader never needs an early-out.
    var lo = origin;
    var hi = origin + size;
    if (inst.clip.z > 0.0 && inst.clip.w > 0.0) {
        lo = max(lo, vec2<f32>(inst.clip.x, inst.clip.y));
        hi = min(hi, vec2<f32>(inst.clip.x + inst.clip.z, inst.clip.y + inst.clip.w));
    }
    // Shadow instances also carry a geometry slice in params (x, y, w, h).
    // The renderer cuts the padded quad into strips around the casting node's
    // opaque interior, so those covered pixels are never rasterised at all.
    if (inst.shape.x > 3.5 && inst.params.z > 0.0 && inst.params.w > 0.0) {
        lo = max(lo, vec2<f32>(inst.params.x, inst.params.y));
        hi = min(hi, vec2<f32>(inst.params.x + inst.params.z,
                               inst.params.y + inst.params.w));
    }
    if (hi.x <= lo.x || hi.y <= lo.y) {
        // Entirely clipped: park every vertex outside the clip volume.
        var culled: VSOut;
        culled.position = vec4<f32>(2.0, 2.0, 2.0, 1.0);
        culled.world = vec2<f32>(0.0);
        culled.rect = inst.rect;
        culled.color = inst.color;
        culled.border_color = inst.border_color;
        culled.radius = inst.radius;
        culled.params = inst.params;
        culled.shadow = inst.shadow;
        culled.shadow2 = inst.shadow2;
        culled.shadow_color = inst.shadow_color;
        culled.shapev = inst.shape;
        culled.grad_from = inst.grad_from;
        culled.grad_to = inst.grad_to;
        culled.grad_axis = inst.grad_axis;
        culled.simple = 0u;
        return culled;
    }
    origin = lo;
    size = hi - lo;

    let p = origin + QUAD[vid] * size;

    var out: VSOut;
    out.position = vec4<f32>(
        (p.x / globals.resolution.x) * 2.0 - 1.0,
        1.0 - (p.y / globals.resolution.y) * 2.0,
        0.0, 1.0);
    out.world = p;
    out.rect = inst.rect;
    out.color = inst.color;
    out.border_color = inst.border_color;
    out.radius = inst.radius;
    out.params = inst.params;
    out.shadow = inst.shadow;
    out.shadow2 = inst.shadow2;
    out.shadow_color = inst.shadow_color;
    out.shapev = inst.shape;
    out.grad_from = inst.grad_from;
    out.grad_to = inst.grad_to;
    out.grad_axis = inst.grad_axis;
    out.simple = select(0u, 1u, simple);
    return out;
}

fn sd_rounded_box(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>) -> f32 {
    return sd_rounded_box_power(p, half, r, 0.0);
}

// The same box with a power-norm instead of length(): |x|^n + |y|^n = rr^n,
// n = power. 4 is Discord's squircle; 0 keeps circular corners.
fn sd_rounded_box_power(p: vec2<f32>, half: vec2<f32>, r: vec4<f32>, power: f32) -> f32 {
    let radius = select(select(r.x, r.w, p.y > 0.0),
                        select(r.y, r.z, p.y > 0.0),
                        p.x > 0.0);
    let rr = min(radius, min(half.x, half.y));
    let q = abs(p) - half + vec2<f32>(rr, rr);
    let inside = min(max(q.x, q.y), 0.0);
    if (power >= 2.0) {
        let m = max(q, vec2<f32>(0.0));
        let d = pow(pow(m.x, power) + pow(m.y, power), 1.0 / power);
        return d + inside - rr;
    }
    return length(max(q, vec2<f32>(0.0))) + inside - rr;
}

fn sd_segment(p: vec2<f32>, a: vec2<f32>, b: vec2<f32>) -> f32 {
    let pa = p - a;
    let ba = b - a;
    let h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.0001), 0.0, 1.0);
    return length(pa - ba * h);
}

// Capsule across the box at any angle. The segment is shortened by half the
// line width so the round caps stay inside the instance quad.
fn sd_line(p: vec2<f32>, half: vec2<f32>, angle: f32, width: f32) -> f32 {
    let dir = vec2<f32>(cos(angle), sin(angle));
    let room = max(half - vec2<f32>(width * 0.5, width * 0.5), vec2<f32>(0.0, 0.0));
    var len = 100000.0;
    if (abs(dir.x) > 0.0001) {
        len = min(len, room.x / abs(dir.x));
    }
    if (abs(dir.y) > 0.0001) {
        len = min(len, room.y / abs(dir.y));
    }
    return sd_segment(p, dir * -len, dir * len) - width * 0.5;
}

// Regular polygon (triangles included) with a circumradius, rotated. The point
// is folded into the sector of its nearest edge, so one segment test is enough.
fn sd_polygon(p: vec2<f32>, radius: f32, sides: f32, rot: f32) -> f32 {
    let step = 6.28318530718 / max(sides, 3.0);
    let a = atan2(p.y, p.x) - rot;
    let sector = floor((a + step * 0.5) / step);
    let centre = sector * step;
    let v0 = vec2<f32>(cos(centre - step * 0.5), sin(centre - step * 0.5)) * radius;
    let v1 = vec2<f32>(cos(centre + step * 0.5), sin(centre + step * 0.5)) * radius;
    let edge = v1 - v0;
    let d = sd_segment(p, v0, v1);
    // The centre is always inside, so its side of the edge defines the sign.
    let side = edge.x * (p.y - v0.y) - edge.y * (p.x - v0.x);
    let middle = edge.x * (0.0 - v0.y) - edge.y * (0.0 - v0.x);
    return select(d, -d, side * middle > 0.0);
}

// A circle is exact; on a non-square box this is the usual elliptical approx.
fn sd_ellipse(p: vec2<f32>, half: vec2<f32>) -> f32 {
    let r = min(half.x, half.y);
    let q = p / max(half, vec2<f32>(0.0001, 0.0001));
    return (length(q) - 1.0) * r;
}

// Diagnostic underlines: one analytic stroke driven by the box width, so a
// span over a 100k-px line still costs a single SDF instance. `style` is the
// public UnderlineStyle (0 wavy, 1 straight, 2 dotted, 3 double).
fn sd_underline(style: f32, p: vec2<f32>, half: vec2<f32>, thickness: f32) -> f32 {
    let t = max(thickness, 0.6);
    // Double: two hairlines one pixel apart.
    if (style > 2.5) {
        let off = max(t * 1.2, 1.0);
        return min(abs(p.y - off), abs(p.y + off)) - t * 0.5;
    }
    // Dotted: exact distance to the nearest dot centre along x.
    if (style > 1.5) {
        let period = max(t * 3.0, 3.0);
        let dx = p.x - round(p.x / period) * period;
        return length(vec2<f32>(dx, p.y)) - max(t * 0.9, 0.7);
    }
    // Straight: a single hairline through the box centre.
    if (style > 0.5) {
        return abs(p.y) - t * 0.5;
    }
    // Wavy: sine with a 4-px period at t = 1, amplitude sized to the box.
    let amp = clamp(half.y - t * 0.6, 0.8, 2.2);
    let wave = sin(p.x * 1.5707963 / max(t, 0.6)) * amp;
    return abs(p.y - wave) - t * 0.5;
}

fn shape_distance(kind: f32, shapev: vec4<f32>, radius: vec4<f32>,
                  p: vec2<f32>, half: vec2<f32>) -> f32 {
    if (kind > 4.5) {
        return sd_underline(shapev.w, p, half, shapev.y);
    }
    if (kind > 2.5) {
        return sd_ellipse(p, half);
    }
    if (kind > 1.5) {
        return sd_polygon(p, min(half.x, half.y), shapev.w, shapev.z);
    }
    if (kind > 0.5) {
        return sd_line(p, half, shapev.z, max(shapev.y * 2.0, 0.5));
    }
    // For a rect, shape.y carries the superellipse exponent (0 = circle).
    return sd_rounded_box_power(p, half, radius, shapev.y);
}

@fragment
fn fs_main(in: VSOut) -> @location(0) vec4<f32> {
    // One physical pixel of transition, in logical px. Computed before any
    // branch so the derivative stays in uniform control flow. Every SDF below
    // has a gradient of one, so this is the width they would report.
    let aa = max(fwidth(in.world.x) * 0.5, 0.25);

    // Plain opaque fill: the quad is exactly the rect, so this is the answer.
    if (in.simple != 0u) {
        return in.color;
    }

    let size = vec2<f32>(in.rect.z, in.rect.w);
    let half = size * 0.5;
    let p = in.world - vec2<f32>(in.rect.x, in.rect.y) - half;

    // Interior fast path for rounded rectangles: away from the corners and
    // the border ring the SDF is strictly negative (coverage 1, ring 0).
    // Large panels spend almost every fragment here, so skipping the SDF,
    // the two smoothsteps and the border math matters on integrated GPUs.
    if (in.shapev.x <= 0.5 && in.shapev.y <= 0.5) {
        let max_radius = max(max(in.radius.x, in.radius.y),
                             max(in.radius.z, in.radius.w));
        let border = max(in.params.x, 0.0);
        let inset = max_radius + border + aa * 2.0 + 0.5;
        var interior = abs(p.x) <= half.x - inset && abs(p.y) <= half.y - inset;
        // Rounded-full squares are exact circles. Their large radii defeat
        // the box inset above, so test the circle directly with a squared
        // distance (no sqrt/SDF) for the whole opaque disc interior.
        let min_radius = min(min(in.radius.x, in.radius.y),
                             min(in.radius.z, in.radius.w));
        let min_half = min(half.x, half.y);
        if (!interior && abs(half.x - half.y) <= 0.01 &&
            min_radius >= min_half - 0.01) {
            let rr = min_half - (border + aa * 2.0 + 0.5);
            interior = rr > 0.0 && dot(p, p) <= rr * rr;
        }
        if (interior) {
            var fill_color = in.color;
            if (in.params.z > 0.0) {
                let axis = in.grad_axis.xy;
                let local = (in.world - vec2<f32>(in.rect.x, in.rect.y)) /
                            max(size, vec2<f32>(0.0001, 0.0001));
                let t = clamp(dot(local - vec2<f32>(0.5), axis) + 0.5, 0.0, 1.0);
                fill_color = mix(in.grad_from, in.grad_to, t);
            }
            return fill_color;
        }
    }

    // Kind 4 is a pure shadow instance: coverage only, no fill and no ring.
    // Spread moves the silhouette and its radii together, so the shadow keeps
    // the node's shape; several instances stack far to near.
    if (in.shapev.x > 3.5) {
        // Dispersion per axis: the uniform spread plus the lateral/vertical
        // extras. Radii take the smaller growth so corners stay inside.
        let gx = in.shadow.y + in.shadow.z;
        let gy = in.shadow.y + in.shadow.w;
        let s_half = max(half + vec2<f32>(gx, gy), vec2<f32>(0.0));
        let s_radius = max(in.radius + vec4<f32>(min(gx, gy)), vec4<f32>(0.0));
        // Specialised rounded-box SDF for the shadow core: identical to
        // sd_rounded_box_power(power = 0), but the straight-edge and interior
        // cases skip length()/sqrt entirely.
        let ps = p - vec2<f32>(in.shadow2.x, in.shadow2.y);
        let sr = select(select(s_radius.x, s_radius.w, ps.y > 0.0),
                        select(s_radius.y, s_radius.z, ps.y > 0.0),
                        ps.x > 0.0);
        let rr = min(sr, min(s_half.x, s_half.y));
        let sq = abs(ps) - s_half + vec2<f32>(rr);
        let sm = max(sq.x, sq.y);
        let ds = select(length(sq), sm, sq.x <= 0.0 || sq.y <= 0.0) - rr;
        let blur = max(in.shadow.x, 0.0);
        // Outside the falloff the coverage is exactly zero; skip the blend
        // entirely. Inside the core it is exactly one, so smoothstep is not
        // needed there either.
        let edge = select(aa, blur, blur > 0.0);
        if (ds >= edge) {
            discard;
        }
        var cov = 1.0;
        if (ds > -edge) {
            if (blur <= 0.0) {
                cov = 1.0 - smoothstep(-aa, aa, ds);
            } else {
                cov = 1.0 - smoothstep(-blur, blur, ds);
            }
        }
        // Intensity pushes the core, opacity dims the whole falloff.
        let lit = min(cov * max(in.shadow2.z, 0.0), 1.0)
                * clamp(in.shadow2.w, 0.0, 1.0);
        return vec4<f32>(in.shadow_color.rgb * lit, in.shadow_color.a * lit);
    }

    let d = shape_distance(in.shapev.x, in.shapev, in.radius, p, half);

    let border_w = max(in.params.x, 0.0);
    let body = 1.0 - smoothstep(-aa, aa, d);
    let inner = 1.0 - smoothstep(-border_w - aa, -border_w + aa, d);
    let ring = clamp(body - inner, 0.0, 1.0);

    // A gradient replaces the flat fill; the border keeps its own colour. The
    // ramp is projected on the node's own box, so it follows the painted rect
    // rather than the clipped quad.
    var fill_color = in.color;
    if (in.params.z > 0.0) {
        let axis = in.grad_axis.xy;
        let local = (in.world - vec2<f32>(in.rect.x, in.rect.y)) /
                    max(size, vec2<f32>(0.0001, 0.0001));
        let t = clamp(dot(local - vec2<f32>(0.5), axis) + 0.5, 0.0, 1.0);
        fill_color = mix(in.grad_from, in.grad_to, t);
    }

    // Progressive border paint: when packed (shape.w > 0.5, rect kind only),
    // the four flat color slots carry stops at 0, p1, p2, 1 and interpolate
    // premultiplied RGBA along the same box-projected axis as the background
    // gradient. Alpha ramps naturally because the colors are premultiplied.
    var border_color = in.border_color;
    if (in.shapev.x < 0.5 && in.shapev.w > 0.5) {
        let p2 = clamp(in.shapev.w - 1.0, 0.0, 1.0);
        let p1 = clamp(in.params.w, 0.0, 1.0);
        let axis = in.grad_axis.zw;
        let local = (in.world - vec2<f32>(in.rect.x, in.rect.y)) /
                    max(size, vec2<f32>(0.0001, 0.0001));
        let t = clamp(dot(local - vec2<f32>(0.5), axis) + 0.5, 0.0, 1.0);
        if (t <= p1) {
            let k = select(0.0, t / max(p1, 0.00001), p1 > 0.00001);
            border_color = mix(in.shadow, in.shadow2, k);
        } else if (t <= p2) {
            border_color = mix(in.shadow2, in.shadow_color,
                               (t - p1) / max(p2 - p1, 0.00001));
        } else {
            border_color = mix(in.shadow_color, in.border_color,
                               (t - p2) / max(1.0 - p2, 0.00001));
        }
    }

    let fill = max(inner, 0.0);
    var rgb = fill_color.rgb * fill + border_color.rgb * ring;
    var a = fill_color.a * fill + border_color.a * ring;

    a = clamp(a, 0.0, 1.0);
    rgb = clamp(rgb, vec3<f32>(0.0), vec3<f32>(a));
    return vec4<f32>(rgb, a);
}
