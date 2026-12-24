// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <bamboo/canvas/CanvasPreset.hpp>

#include <bamboo/core/log.hpp>
#include <bamboo/json/json.hpp>
#include <bamboo/ui/theme.hpp>

#include "assets/embedded_assets.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace bamboo::canvas {

namespace {
namespace fs = std::filesystem;
constexpr std::string_view kCanvasAssetRoot = "canvas";

uint64_t hash_text(std::string_view text, uint64_t seed = 1469598103934665603ull) {
    uint64_t h = seed;
    for (const unsigned char c : text) {
        h ^= uint64_t(c);
        h *= 1099511628211ull;
    }
    return h;
}
std::string fingerprint(const std::string& text) { return std::to_string(hash_text(text)); }

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parse_hex_color(std::string_view text, Color& out) {
    if (text.size() < 4 || text[0] != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) if (hex_digit(c) < 0) return false;
    auto byte = [&](size_t i) { return uint8_t(hex_digit(text[i]) * 16 + hex_digit(text[i + 1])); };
    if (text.size() == 3) {
        out = Color{uint8_t(hex_digit(text[0]) * 17), uint8_t(hex_digit(text[1]) * 17),
                    uint8_t(hex_digit(text[2]) * 17), 255};
        return true;
    }
    out = Color{byte(0), byte(2), byte(4), text.size() == 8 ? byte(6) : uint8_t(255)};
    return true;
}

bool resolve_color(std::string_view text, Color& out) {
    if (parse_hex_color(text, out)) return true;
    const Theme& th = Theme::current();
    if (text == "bg") { out = th.bg; return true; }
    if (text == "surface") { out = th.surface; return true; }
    if (text == "fg") { out = th.fg; return true; }
    if (text == "fg_muted") { out = th.fg_muted; return true; }
    if (text == "border") { out = th.border; return true; }
    if (text == "primary") { out = th.primary; return true; }
    if (text == "danger") { out = th.danger; return true; }
    if (text == "success") { out = th.success; return true; }
    return false;
}

float num(const json::Value& obj, std::string_view key, float fallback) {
    const json::Value* v = obj.get(key);
    return v && v->kind == json::Value::Kind::Number ? float(v->number) : fallback;
}

bool read_paint(const json::Value* v, Paint& out, std::string* error) {
    if (!v) return true;
    if (v->kind == json::Value::Kind::String) {
        Color c{};
        if (!resolve_color(v->string, c)) {
            if (error) *error = "canvas preset: invalid color '" + v->string + "'";
            return false;
        }
        out = Paint::solid(c);
        return true;
    }
    if (v->kind != json::Value::Kind::Object) {
        if (error) *error = "canvas preset: paint must be a color string or gradient object";
        return false;
    }
    const json::Value* kind = v->get("kind");
    if (!kind || kind->kind != json::Value::Kind::String) {
        if (error) *error = "canvas preset: gradient needs kind linear|radial";
        return false;
    }
    std::vector<GradientStop> stops;
    if (const json::Value* list = v->get("stops"); list && list->kind == json::Value::Kind::Array) {
        for (const json::Value& s : list->array) {
            if (s.kind != json::Value::Kind::Object) continue;
            GradientStop stop;
            stop.offset = num(s, "offset", 0.0f);
            const json::Value* c = s.get("color");
            if (!c || c->kind != json::Value::Kind::String || !resolve_color(c->string, stop.color)) {
                if (error) *error = "canvas preset: gradient stop needs a valid color";
                return false;
            }
            stops.push_back(stop);
        }
    }
    if (stops.size() < 2) {
        if (error) *error = "canvas preset: gradient needs at least two stops";
        return false;
    }
    std::sort(stops.begin(), stops.end(),
              [](const GradientStop& a, const GradientStop& b) { return a.offset < b.offset; });
    auto read_pair = [&](const char* key, float& x, float& y) -> bool {
        const json::Value* p = v->get(key);
        if (!p || p->kind != json::Value::Kind::Array || p->array.size() != 2) return false;
        x = float(p->array[0].number);
        y = float(p->array[1].number);
        return true;
    };
    Paint p;
    if (kind->string == "linear") {
        float x0 = 0, y0 = 0, x1 = 1, y1 = 0;
        if (!read_pair("from", x0, y0) || !read_pair("to", x1, y1)) {
            if (error) *error = "canvas preset: linear gradient needs from/to [x,y]";
            return false;
        }
        p.kind = PaintKind::LinearGradient;
        p.gradient.kind = Gradient::Kind::Linear;
        p.gradient.x0 = x0; p.gradient.y0 = y0; p.gradient.x1 = x1; p.gradient.y1 = y1;
        p.gradient.stops = std::move(stops);
    } else if (kind->string == "radial") {
        p.kind = PaintKind::RadialGradient;
        p.gradient.kind = Gradient::Kind::Radial;
        p.gradient.cx = num(*v, "cx", 0.5f);
        p.gradient.cy = num(*v, "cy", 0.5f);
        p.gradient.radius = num(*v, "radius", 1.0f);
        p.gradient.r1 = p.gradient.radius;
        p.gradient.stops = std::move(stops);
    } else {
        if (error) *error = "canvas preset: gradient kind must be linear|radial";
        return false;
    }
    out = std::move(p);
    return true;
}

std::vector<fs::path> executable_roots() {
    std::vector<fs::path> roots;
#if defined(__unix__) || defined(__APPLE__)
    std::error_code error;
    const fs::path self = fs::read_symlink("/proc/self/exe", error);
    if (!error) {
        roots.push_back(self.parent_path());
        roots.push_back(self.parent_path().parent_path());
    }
#endif
    return roots;
}

std::vector<fs::path> resolve_roots(std::string_view asset_root) {
    std::vector<fs::path> roots;
    if (!asset_root.empty()) {
        roots.emplace_back(fs::path(asset_root));
    } else {
        roots.emplace_back(kCanvasAssetRoot);
        for (const fs::path& root : executable_roots()) roots.push_back(root / kCanvasAssetRoot);
    }
    std::vector<fs::path> unique;
    for (const fs::path& root : roots) {
        std::error_code error;
        const fs::path canonical = fs::weakly_canonical(root, error);
        if (error) continue;
        if (std::find(unique.begin(), unique.end(), canonical) != unique.end()) continue;
        unique.push_back(canonical);
    }
    return unique;
}

bool read_text(const fs::path& path, std::string* text) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    text->assign((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return true;
}

std::unique_ptr<CanvasPreset> parse_preset(std::string_view json_text, std::string* error,
                                           std::string_view path) {
    auto fail = [&](std::string message) -> std::unique_ptr<CanvasPreset> {
        if (error) *error = std::string(path) + ": " + std::move(message);
        return nullptr;
    };
    json::Parser parser(json_text);
    std::string parse_error;
    auto root = parser.parse(&parse_error);
    if (!root || root->kind != json::Value::Kind::Object) {
        return fail("invalid JSON: " + parse_error);
    }
    auto preset = std::make_unique<CanvasPreset>();
    const json::Value* id = root->get("id");
    if (!id || id->kind != json::Value::Kind::String) return fail("missing id");
    preset->id = id->string;
    const json::Value* name = root->get("name");
    if (!name || name->kind != json::Value::Kind::String) return fail("missing name");
    preset->name = name->string;
    const json::Value* desc = root->get("description");
    if (!desc || desc->kind != json::Value::Kind::String) return fail("missing description");
    preset->description = desc->string;
    preset->width = num(*root, "width", kDefaultCanvasWidth);
    preset->height = num(*root, "height", kDefaultCanvasHeight);
    preset->radius = num(*root, "radius", kDefaultCanvasRadius);
    preset->paint_hz = num(*root, "paint_hz", kDefaultCanvasPaintHz);
    preset->json = std::string(json_text);
    preset->source_path = std::string(path);
    preset->valid = true;
    return preset;
}

} // namespace

bool apply_preset(Canvas2D& canvas, std::string_view json_text, std::string* error) {
    json::Parser parser(json_text);
    std::string parse_error;
    auto root = parser.parse(&parse_error);
    if (!root || root->kind != json::Value::Kind::Object) {
        if (error) *error = "canvas preset: invalid JSON: " + parse_error;
        return false;
    }
    const json::Value* commands = root->get("commands");
    if (!commands || commands->kind != json::Value::Kind::Array) {
        if (error) *error = "canvas preset: \"commands\" array is required";
        return false;
    }
    canvas.clear();
    canvas.reset_state();
    for (const json::Value& cmd : commands->array) {
        if (cmd.kind != json::Value::Kind::Object) {
            if (error) *error = "canvas preset: command must be an object";
            return false;
        }
        const json::Value* op = cmd.get("op");
        if (!op || op->kind != json::Value::Kind::String) {
            if (error) *error = "canvas preset: command needs \"op\"";
            return false;
        }
        canvas.save();
        if (const json::Value* cl = cmd.get("clip");
            cl && cl->kind == json::Value::Kind::Array && cl->array.size() == 4) {
            canvas.set_clip_rect(float(cl->array[0].number), float(cl->array[1].number),
                                 float(cl->array[2].number), float(cl->array[3].number));
        }
        if (const json::Value* al = cmd.get("alpha"); al && al->kind == json::Value::Kind::Number) {
            canvas.set_global_alpha(float(al->number));
        }
        Paint fill{}, stroke{};
        if (!read_paint(cmd.get("fill"), fill, error)) return false;
        if (!read_paint(cmd.get("stroke"), stroke, error)) return false;
        if (fill.kind != PaintKind::None) canvas.set_fill(fill);
        if (stroke.kind != PaintKind::None) canvas.set_stroke(stroke);
        if (cmd.get("line_width")) canvas.set_line_width(num(cmd, "line_width", 1.0f));
        if (op->string == "fill_rect") {
            canvas.fill_rect(num(cmd, "x", 0), num(cmd, "y", 0), num(cmd, "w", 0),
                             num(cmd, "h", 0));
        } else if (op->string == "round_rect") {
            canvas.fill_round_rect(num(cmd, "x", 0), num(cmd, "y", 0), num(cmd, "w", 0),
                                   num(cmd, "h", 0), num(cmd, "radius", 0));
        } else if (op->string == "stroke_rect") {
            canvas.stroke_rect(num(cmd, "x", 0), num(cmd, "y", 0), num(cmd, "w", 0),
                               num(cmd, "h", 0), num(cmd, "radius", 0));
        } else if (op->string == "fill_circle") {
            canvas.fill_circle(num(cmd, "cx", 0), num(cmd, "cy", 0), num(cmd, "r", 1));
        } else if (op->string == "circle") {
            canvas.stroke_circle(num(cmd, "cx", 0), num(cmd, "cy", 0), num(cmd, "r", 1));
        } else if (op->string == "fill_ellipse") {
            canvas.fill_ellipse(num(cmd, "cx", 0), num(cmd, "cy", 0), num(cmd, "rx", 1),
                                num(cmd, "ry", 1));
        } else if (op->string == "ellipse") {
            canvas.stroke_ellipse(num(cmd, "cx", 0), num(cmd, "cy", 0), num(cmd, "rx", 1),
                                  num(cmd, "ry", 1));
        } else if (op->string == "line") {
            canvas.draw_line(num(cmd, "x0", 0), num(cmd, "y0", 0), num(cmd, "x1", 0),
                             num(cmd, "y1", 0));
        } else if (op->string == "polygon" || op->string == "polyline") {
            std::vector<CanvasPoint> pts;
            if (const json::Value* list = cmd.get("points");
                list && list->kind == json::Value::Kind::Array) {
                for (const json::Value& p : list->array) {
                    if (p.kind == json::Value::Kind::Array && p.array.size() == 2) {
                        pts.push_back({float(p.array[0].number), float(p.array[1].number)});
                    }
                }
            }
            if (op->string == "polygon") canvas.fill_polygon(pts);
            else canvas.stroke_polygon(pts, cmd.get("closed") == nullptr ||
                                               (cmd.get("closed")->kind == json::Value::Kind::Bool &&
                                                cmd.get("closed")->boolean));
            if (op->string == "polygon" && stroke.kind != PaintKind::None)
                canvas.stroke_polygon(pts, true);
        } else if (op->string == "text") {
            const json::Value* text = cmd.get("text");
            if (!text || text->kind != json::Value::Kind::String) {
                if (error) *error = "canvas preset: text command needs \"text\"";
                return false;
            }
            canvas.set_font(num(cmd, "size", 14.0f),
                            cmd.get("bold") && cmd.get("bold")->kind == json::Value::Kind::Bool &&
                                cmd.get("bold")->boolean);
            if (const json::Value* align = cmd.get("align");
                align && align->kind == json::Value::Kind::String) {
                if (align->string == "center") canvas.set_text_align(CanvasTextAlign::Center);
                else if (align->string == "right") canvas.set_text_align(CanvasTextAlign::Right);
                else canvas.set_text_align(CanvasTextAlign::Left);
            }
            canvas.fill_text(text->string, num(cmd, "x", 0), num(cmd, "y", 0));
        } else {
            if (error) *error = "canvas preset: unknown op '" + op->string + "'";
            canvas.restore();
            return false;
        }
        canvas.restore();
    }
    canvas.request_redraw();
    return true;
}

std::vector<CanvasPresetLibrary::DiskFile> CanvasPresetLibrary::scan() const {
    std::vector<DiskFile> files;
    for (const fs::path& root : m_roots) {
        std::error_code error;
        if (!fs::is_directory(root, error)) continue;
        for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, error),
             end;
             it != end; it.increment(error)) {
            if (error) break;
            if (!it->is_regular_file(error)) continue;
            if (it->path().extension() != ".json") continue;
            DiskFile file;
            file.path = it->path().string();
            if (!read_text(it->path(), &file.text)) continue;
            file.hash = fingerprint(file.text);
            files.push_back(std::move(file));
        }
    }
    std::sort(files.begin(), files.end(),
              [](const DiskFile& a, const DiskFile& b) { return a.path < b.path; });
    return files;
}

void CanvasPresetLibrary::apply(const std::vector<DiskFile>& files) {
    std::map<std::string, CanvasPreset, std::less<>> previous = std::move(m_presets);
    m_presets.clear();
    for (const assets::EmbeddedCanvas& embedded : assets::canvases()) {
        std::string error;
        auto parsed = parse_preset(embedded.json, &error, embedded.path);
        if (!parsed) {
            BAMBOO_WARN("canvas preset '%s' invalid: %s", embedded.path, error.c_str());
            continue;
        }
        m_presets[parsed->id] = std::move(*parsed);
    }
    for (const DiskFile& file : files) {
        std::string error;
        auto parsed = parse_preset(file.text, &error, file.path);
        if (!parsed) {
            BAMBOO_WARN("%s", error.c_str());
            continue;
        }
        m_presets[parsed->id] = std::move(*parsed);
    }
    ++m_version;
}

void CanvasPresetLibrary::load(std::string_view asset_root) {
    m_roots = resolve_roots(asset_root);
    const std::vector<DiskFile> files = scan();
    m_hashes.clear();
    for (const DiskFile& file : files) m_hashes[file.path] = file.hash;
    apply(files);
}

bool CanvasPresetLibrary::reload_if_changed() {
    const std::vector<DiskFile> files = scan();
    std::map<std::string, std::string, std::less<>> hashes;
    for (const DiskFile& file : files) hashes[file.path] = file.hash;
    if (hashes == m_hashes) return false;
    apply(files);
    m_hashes = std::move(hashes);
    BAMBOO_INFO("canvas presets: %zu preset(s) after reload", m_presets.size());
    return true;
}

const CanvasPreset* CanvasPresetLibrary::find(std::string_view id) const {
    const auto it = m_presets.find(std::string(id));
    return it == m_presets.end() ? nullptr : &it->second;
}

std::vector<const CanvasPreset*> CanvasPresetLibrary::presets() const {
    std::vector<const CanvasPreset*> out;
    out.reserve(m_presets.size());
    for (const auto& [id, preset] : m_presets) {
        (void)id;
        out.push_back(&preset);
    }
    return out;
}

CanvasPresetLibrary& library() {
    static CanvasPresetLibrary instance;
    return instance;
}

bool poll_assets(bool force) {
    static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(2);
    const auto now = std::chrono::steady_clock::now();
    if (!force && now - last < std::chrono::seconds(1)) return false;
    last = now;
    CanvasPresetLibrary& lib = library();
    if (lib.size() == 0) lib.load();
    return lib.reload_if_changed();
}

} // namespace bamboo::canvas
