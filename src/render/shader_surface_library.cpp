#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceLibrary.hpp>

#include <bamboo/core/log.hpp>
#include <bamboo/json/json.hpp>
#include <bamboo/ui/theme.hpp>

#include "assets/embedded_assets.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <cstring>

#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

namespace bamboo::shadersurface {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kSurfaceAssetRoot = "shaders/surfaces";

uint64_t hash_text(std::string_view text, uint64_t seed = 1469598103934665603ull) {
    uint64_t h = seed;
    for (const unsigned char c : text) {
        h ^= uint64_t(c);
        h *= 1099511628211ull;
    }
    return h;
}

std::string fingerprint(const std::string& text) {
    return std::to_string(hash_text(text));
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' ||
                             text.front() == '\n' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' ||
                             text.back() == '\n' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return std::string(text);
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
        roots.emplace_back(kSurfaceAssetRoot);
        for (const fs::path& root : executable_roots()) roots.push_back(root / kSurfaceAssetRoot);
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

} // namespace

bool parse_hex_color(std::string_view text, std::array<float, 4>& out) {
    text = std::string_view(trim(text));
    if (text.size() < 4 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }
    auto byte = [&](size_t i) { return float(hex_digit(text[i]) * 16 + hex_digit(text[i + 1])); };
    if (text.size() == 3) {
        out = {float(hex_digit(text[0]) * 17) / 255.0f,
               float(hex_digit(text[1]) * 17) / 255.0f,
               float(hex_digit(text[2]) * 17) / 255.0f, 1.0f};
        return true;
    }
    out = {byte(0) / 255.0f, byte(2) / 255.0f, byte(4) / 255.0f,
           text.size() == 8 ? byte(6) / 255.0f : 1.0f};
    return true;
}

Color resolve_color(std::string_view text, Color fallback) {
    std::array<float, 4> v{};
    if (!resolve_color_text(text, v)) return fallback;
    const auto channel = [](float x) {
        return uint8_t(std::clamp(x * 255.0f + 0.5f, 0.0f, 255.0f));
    };
    return Color{channel(v[0]), channel(v[1]), channel(v[2]), channel(v[3])};
}

bool resolve_color_text(std::string_view text, std::array<float, 4>& out) {
    const std::string t = trim(text);
    if (t.empty()) return false;
    if (parse_hex_color(t, out)) return true;
    const Theme& th = Theme::current();
    auto put = [&](Color c) {
        out = {float(c.r) / 255.0f, float(c.g) / 255.0f, float(c.b) / 255.0f,
               float(c.a) / 255.0f};
    };
    if (t == "bg") { put(th.bg); return true; }
    if (t == "surface") { put(th.surface); return true; }
    if (t == "surface_alt") { put(th.surface_alt); return true; }
    if (t == "fg") { put(th.fg); return true; }
    if (t == "fg_muted") { put(th.fg_muted); return true; }
    if (t == "border") { put(th.border); return true; }
    if (t == "primary") { put(th.primary); return true; }
    if (t == "primary_fg") { put(th.primary_fg); return true; }
    if (t == "danger") { put(th.danger); return true; }
    if (t == "success") { put(th.success); return true; }
    return false;
}

std::optional<ShaderSurfaceManifest> parse_manifest(std::string_view json_text,
                                                    std::string_view wgsl,
                                                    std::string* error) {
    auto fail = [&](std::string message) -> std::optional<ShaderSurfaceManifest> {
        if (error) *error = std::move(message);
        return std::nullopt;
    };
    json::Parser parser(json_text);
    std::string parse_error;
    auto root = parser.parse(&parse_error);
    if (!root || root->kind != json::Value::Kind::Object) {
        return fail("surface manifest: invalid JSON: " + parse_error);
    }
    ShaderSurfaceManifest m;
    auto string_field = [&](std::string_view key, std::string& out, bool required) {
        const json::Value* v = root->get(key);
        if (!v || v->kind != json::Value::Kind::String || v->string.empty()) {
            if (required) {
                fail("surface manifest: missing \"" + std::string(key) + "\"");
                return false;
            }
            return true;
        }
        out = v->string;
        return true;
    };
    if (!string_field("id", m.id, true) || !string_field("name", m.name, true) ||
        !string_field("description", m.description, true) ||
        !string_field("attribution", m.attribution, true) ||
        !string_field("license", m.license, true)) {
        return std::nullopt;
    }
    if (m.id.empty() || m.id[0] < 'a' || m.id[0] > 'z') return fail("surface manifest: invalid id");
    for (char c : m.id) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
            return fail("surface manifest: invalid id '" + m.id + "'");
        }
    }
    const json::Value* schema = root->get("schema");
    if (!schema || schema->kind != json::Value::Kind::Number || int(schema->number) != 1) {
        return fail("surface manifest: unsupported schema (expected 1)");
    }
    if (const json::Value* alpha = root->get("alpha_mode")) {
        if (alpha->kind != json::Value::Kind::String ||
            (alpha->string != "straight" && alpha->string != "premultiplied")) {
            return fail("surface manifest: alpha_mode must be straight|premultiplied");
        }
        m.alpha_mode = alpha->string;
        m.premultiplied = alpha->string == "premultiplied";
    }
    if (const json::Value* pointer = root->get("pointer")) {
        if (pointer->kind != json::Value::Kind::Object) {
            return fail("surface manifest: pointer must be an object");
        }
        if (const json::Value* v = pointer->get("interactive")) {
            if (v->kind != json::Value::Kind::Bool) {
                return fail("surface manifest: pointer.interactive must be boolean");
            }
            m.pointer_interaction = v->boolean;
        }
        auto read_ease = [&](std::string_view key, float& out) -> bool {
            const json::Value* v = pointer->get(key);
            if (!v) return true;
            if (v->kind != json::Value::Kind::Number || v->number < 0.0) {
                fail("surface manifest: pointer." + std::string(key) + " must be >= 0");
                return false;
            }
            out = float(v->number);
            return true;
        };
        if (!read_ease("ease", m.pointer_ease) ||
            !read_ease("enter_ease", m.pointer_enter_ease) ||
            !read_ease("leave_ease", m.pointer_leave_ease)) {
            return std::nullopt;
        }
        if (m.pointer_enter_ease <= 0.0f) m.pointer_enter_ease = m.pointer_ease;
        if (m.pointer_leave_ease <= 0.0f) m.pointer_leave_ease = m.pointer_ease;
    }
    if (const json::Value* entry = root->get("entry")) {
        if (entry->kind == json::Value::Kind::Object) {
            if (const json::Value* v = entry->get("vertex"); v && v->kind == json::Value::Kind::String)
                m.vertex_entry = v->string;
            if (const json::Value* v = entry->get("fragment"); v && v->kind == json::Value::Kind::String)
                m.fragment_entry = v->string;
        }
    }
    if (const json::Value* v = root->get("resolution_scale")) {
        if (v->kind != json::Value::Kind::Number ||
            v->number < double(kSurfaceResolutionScaleMin) ||
            v->number > double(kSurfaceResolutionScaleMax)) {
            return fail("surface manifest: resolution_scale must be in [0.125, 4]");
        }
        m.resolution_scale = float(v->number);
    }
    if (const json::Value* v = root->get("paint_hz")) {
        if (v->kind != json::Value::Kind::Number || v->number < 0.0) {
            return fail("surface manifest: paint_hz must be >= 0");
        }
        m.paint_hz = float(v->number);
    }
    const json::Value* uniforms = root->get("uniforms");
    if (!uniforms || uniforms->kind != json::Value::Kind::Object || uniforms->object.empty()) {
        return fail("surface manifest: \"uniforms\" object is required");
    }
    std::array<uint32_t, kSurfaceParamSlots> used_components{};
    for (const auto& [name, u] : uniforms->object) {
        if (u.kind != json::Value::Kind::Object) return fail("surface uniform '" + name + "' must be an object");
        UniformSpec spec;
        spec.name = name;
        const json::Value* type = u.get("type");
        if (!type || type->kind != json::Value::Kind::String ||
            (type->string != "number" && type->string != "color")) {
            return fail("surface uniform '" + name + "': type must be number|color");
        }
        spec.type = type->string == "color" ? UniformType::Color : UniformType::Number;
        const json::Value* slot = u.get("slot");
        const json::Value* component = u.get("component");
        if (!slot || !component || slot->kind != json::Value::Kind::Number ||
            component->kind != json::Value::Kind::Number || slot->number < 0 || slot->number > 15 ||
            component->number < 0 || component->number > 3) {
            return fail("surface uniform '" + name + "': invalid slot/component");
        }
        spec.slot = int(slot->number);
        spec.component = int(component->number);
        if (spec.type == UniformType::Color && spec.component != 0) {
            return fail("surface uniform '" + name + "': color uniforms need component 0");
        }
        const uint32_t bits = spec.type == UniformType::Color ? 0xFu : (1u << spec.component);
        if (used_components[spec.slot] & bits) {
            return fail("surface uniform '" + name + "': overlapping slot/component");
        }
        used_components[spec.slot] |= bits;
        const json::Value* def = u.get("default");
        if (!def) return fail("surface uniform '" + name + "': missing default");
        if (spec.type == UniformType::Number) {
            if (def->kind != json::Value::Kind::Number) {
                return fail("surface uniform '" + name + "': numeric default required");
            }
            spec.default_number = float(def->number);
            if (const json::Value* mn = u.get("min"); mn && mn->kind == json::Value::Kind::Number)
                spec.min_value = float(mn->number);
            if (const json::Value* mx = u.get("max"); mx && mx->kind == json::Value::Kind::Number)
                spec.max_value = float(mx->number);
            if (spec.min_value > spec.max_value) {
                return fail("surface uniform '" + name + "': min > max");
            }
            m.default_params[spec.slot][spec.component] =
                std::clamp(spec.default_number, spec.min_value, spec.max_value);
        } else {
            if (def->kind != json::Value::Kind::String || def->string.empty()) {
                return fail("surface uniform '" + name + "': color default must be a hex string");
            }
            std::array<float, 4> col{};
            if (!parse_hex_color(def->string, col)) {
                return fail("surface uniform '" + name + "': invalid hex color '" + def->string + "'");
            }
            spec.default_color = def->string;
            m.default_params[spec.slot] = col;
        }
        m.uniforms.push_back(std::move(spec));
    }
    m.wgsl = std::string(wgsl);
    if (m.wgsl.find("fn " + m.vertex_entry + "(") == std::string::npos ||
        m.wgsl.find("fn " + m.fragment_entry + "(") == std::string::npos) {
        return fail("surface manifest '" + m.id + "': WGSL lacks entry function(s)");
    }
    m.asset_hash = hash_text(json_text, hash_text(wgsl));
    m.valid = true;
    return m;
}

std::vector<ShaderSurfaceLibrary::DiskFile> ShaderSurfaceLibrary::scan() const {
    std::vector<DiskFile> files;
    for (const fs::path& root : m_roots) {
        std::error_code error;
        if (!fs::is_directory(root, error)) continue;
        for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied,
                                       error),
             end;
             it != end; it.increment(error)) {
            if (error) break;
            if (!it->is_regular_file(error)) continue;
            if (it->path().extension() != ".json") continue;
            DiskFile file;
            file.path = it->path().string();
            if (!read_text(it->path(), &file.text)) continue;
            // The WGSL sibling participates in the change fingerprint.
            const json::Value* shader_name = nullptr;
            json::Parser parser(file.text);
            std::string err;
            (void)err;
            auto parsed = parser.parse(&err);
            std::string wgsl_path = it->path().string();
            wgsl_path.replace(wgsl_path.size() - 5, 5, ".wgsl");
            (void)shader_name;
            if (parsed) {
                if (const json::Value* shader = parsed->get("shader");
                    shader && shader->kind == json::Value::Kind::String && !shader->string.empty()) {
                    wgsl_path = (it->path().parent_path() / shader->string).string();
                }
            }
            std::string wgsl_text;
            if (read_text(wgsl_path, &wgsl_text)) {
                file.text += "\n//__WGSL__\n";
                file.text += wgsl_text;
            }
            file.hash = fingerprint(file.text);
            files.push_back(std::move(file));
        }
    }
    std::sort(files.begin(), files.end(),
              [](const DiskFile& a, const DiskFile& b) { return a.path < b.path; });
    return files;
}

void ShaderSurfaceLibrary::apply(const std::vector<DiskFile>& files) {
    std::map<std::string, ShaderSurfaceManifest, std::less<>> previous = std::move(m_presets);
    m_presets.clear();

    for (const assets::EmbeddedSurface& embedded : assets::surfaces()) {
        std::string error;
        auto parsed = parse_manifest(embedded.json, embedded.wgsl, &error);
        if (!parsed) {
            BAMBOO_WARN("shader surface '%s' invalid: %s", embedded.path, error.c_str());
            continue;
        }
        parsed->source_path = embedded.path;
        m_presets[parsed->id] = std::move(*parsed);
    }
    for (const DiskFile& file : files) {
        // Split off the appended WGSL so the manifest parses its JSON cleanly.
        const std::string marker = "\n//__WGSL__\n";
        const size_t split = file.text.find(marker);
        const std::string_view json_text =
            split == std::string::npos ? std::string_view(file.text)
                                       : std::string_view(file.text).substr(0, split);
        const std::string_view wgsl_text =
            split == std::string::npos ? std::string_view() : std::string_view(file.text).substr(split + marker.size());
        json::Parser parser(json_text);
        std::string err;
        auto root = parser.parse(&err);
        if (!root) {
            BAMBOO_WARN("shader surface '%s' invalid JSON: %s", file.path.c_str(), err.c_str());
            continue;
        }
        std::string id;
        if (const json::Value* v = root->get("id"); v && v->kind == json::Value::Kind::String)
            id = v->string;
        std::string wgsl_path = file.path;
        wgsl_path.replace(wgsl_path.size() - 5, 5, ".wgsl");
        if (const json::Value* shader = root->get("shader");
            shader && shader->kind == json::Value::Kind::String && !shader->string.empty()) {
            wgsl_path = (fs::path(file.path).parent_path() / shader->string).string();
        }
        std::string real_wgsl(wgsl_text);
        if (split == std::string::npos) {
            std::string tmp;
            if (read_text(wgsl_path, &tmp)) real_wgsl = tmp;
        } else {
            // Re-read the sibling file so the resolver applies as well.
            std::string tmp;
            if (read_text(wgsl_path, &tmp)) real_wgsl = tmp;
        }
        std::string error;
        auto parsed = parse_manifest(json_text, real_wgsl, &error);
        if (!parsed) {
            BAMBOO_WARN("shader surface '%s' invalid: %s", file.path.c_str(), error.c_str());
            if (!id.empty()) {
                if (auto old = previous.find(id); old != previous.end()) {
                    m_presets[id] = old->second;
                }
            }
            continue;
        }
        parsed->source_path = file.path;
        m_presets[parsed->id] = std::move(*parsed);
    }
    ++m_version;
}

void ShaderSurfaceLibrary::load(std::string_view asset_root) {
    m_roots = resolve_roots(asset_root);
    const std::vector<DiskFile> files = scan();
    m_hashes.clear();
    for (const DiskFile& file : files) m_hashes[file.path] = file.hash;
    apply(files);
}

bool ShaderSurfaceLibrary::reload_if_changed() {
    const std::vector<DiskFile> files = scan();
    std::map<std::string, std::string, std::less<>> hashes;
    for (const DiskFile& file : files) hashes[file.path] = file.hash;
    if (hashes == m_hashes) return false;
    apply(files);
    m_hashes = std::move(hashes);
    BAMBOO_INFO("shader surfaces: %zu preset(s) after reload", m_presets.size());
    return true;
}

const ShaderSurfaceManifest* ShaderSurfaceLibrary::find(std::string_view id) const {
    const auto it = m_presets.find(std::string(id));
    return it == m_presets.end() ? nullptr : &it->second;
}

std::vector<const ShaderSurfaceManifest*> ShaderSurfaceLibrary::presets() const {
    std::vector<const ShaderSurfaceManifest*> out;
    out.reserve(m_presets.size());
    for (const auto& [id, preset] : m_presets) {
        (void)id;
        out.push_back(&preset);
    }
    return out;
}

ShaderSurfaceLibrary& library() {
    static ShaderSurfaceLibrary instance;
    return instance;
}

bool poll_assets(bool force) {
    static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(2);
    const auto now = std::chrono::steady_clock::now();
    if (!force && now - last < std::chrono::seconds(1)) return false;
    last = now;
    ShaderSurfaceLibrary& lib = library();
    if (lib.size() == 0) lib.load();
    return lib.reload_if_changed();
}

// ── State resolution ───────────────────────────────────────────────────────
uint64_t ShaderSurfaceState::content_signature(double now_seconds) const {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    };
    mix(hash_text(m_preset));
    mix(hash_text(m_texture_path));
    mix(m_manifest_hash);
    mix(uint64_t(std::lround(m_resolution_scale * 1000.0f)));
    mix(m_pointer_follow ? 3u : 1u);
    for (const auto& slot : m_params) {
        for (float v : slot) {
            uint32_t bits = 0;
            std::memcpy(&bits, &v, sizeof(bits));
            mix(bits);
        }
    }
    if (m_animated && m_paint_hz > 0.0f) {
        mix(uint64_t(std::floor(std::max(0.0, now_seconds) * double(m_paint_hz))));
    }
    return h;
}

std::shared_ptr<ShaderSurfaceState> make_state(const ShaderSurfaceProps& props,
                                               std::string* error) {
    ShaderSurfaceLibrary& lib = library();
    if (lib.size() == 0) lib.load();
    auto state = std::make_shared<ShaderSurfaceState>();
    state->m_preset = props.preset;
    state->m_texture_path = props.texture;
    state->m_pointer_follow = props.pointer_follow;
    const ShaderSurfaceManifest* manifest = lib.find(props.preset);
    if (!manifest) {
        state->m_failed = true;
        state->m_error = "shader_surface: unknown preset '" + props.preset + "'";
        if (error) *error = state->m_error;
        BAMBOO_ERROR("%s", state->m_error.c_str());
        return state;
    }
    state->m_manifest = manifest;
    state->m_manifest_hash = manifest->asset_hash;
    state->m_uses_pointer = props.pointer_follow || manifest->pointer_interaction;
    state->m_params = manifest->default_params;
    const float res = props.resolution_scale > 0.0f ? props.resolution_scale
                                                    : manifest->resolution_scale;
    state->m_resolution_scale = std::clamp(res, kSurfaceResolutionScaleMin,
                                           kSurfaceResolutionScaleMax);
    const float hz = props.paint_hz >= 0.0f ? props.paint_hz : manifest->paint_hz;
    state->m_paint_hz = std::max(0.0f, hz);
    state->m_animated = state->m_paint_hz > 0.0f && !props.paused;

    for (const auto& [name, value] : props.numbers) {
        const UniformSpec* spec = manifest->find_uniform(name);
        if (!spec || spec->type != UniformType::Number) {
            state->m_failed = true;
            state->m_error = "shader_surface ('" + manifest->id + "'): unknown number param '" +
                             name + "'";
            break;
        }
        state->m_params[spec->slot][spec->component] =
            std::clamp(float(value), spec->min_value, spec->max_value);
    }
    if (!state->m_failed) {
        for (const auto& [name, text] : props.colors) {
            const UniformSpec* spec = manifest->find_uniform(name);
            if (!spec || spec->type != UniformType::Color) {
                state->m_failed = true;
                state->m_error = "shader_surface ('" + manifest->id + "'): unknown color param '" +
                                 name + "'";
                break;
            }
            std::array<float, 4> col{};
            if (!resolve_color_text(text, col)) {
                state->m_failed = true;
                state->m_error = "shader_surface ('" + manifest->id + "'): invalid color '" +
                                 text + "' for '" + name + "'";
                break;
            }
            state->m_params[spec->slot] = col;
        }
    }
    if (state->m_failed) {
        if (error) *error = state->m_error;
        BAMBOO_ERROR("%s", state->m_error.c_str());
    }
    return state;
}

} // namespace bamboo::shadersurface
