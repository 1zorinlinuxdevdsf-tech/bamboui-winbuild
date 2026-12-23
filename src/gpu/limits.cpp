#include <bamboo/gpu/GpuTypes.hpp>

#include <bamboo/json/json.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace bamboo::gpu {

bool parse_gpu_limits(std::string_view json, GpuLimits& out, std::string* error) {
    json::Parser parser(json);
    std::string parse_error;
    auto root = parser.parse(&parse_error);
    if (!root) {
        if (error) *error = "gpu limits: " + parse_error;
        return false;
    }
    if (root->kind != json::Value::Kind::Object) {
        if (error) *error = "gpu limits: root must be an object";
        return false;
    }
    GpuLimits result = out;
    for (const auto& [key, value] : root->object) {
        auto require_number = [&](uint64_t min_value, uint64_t max_value,
                                  uint32_t& field) {
            if (value.kind != json::Value::Kind::Number || value.number < double(min_value) ||
                value.number > double(max_value)) {
                if (error && error->empty())
                    *error = "gpu limits: '" + key + "' must be a number in [" +
                             std::to_string(min_value) + ", " + std::to_string(max_value) + "]";
                return false;
            }
            field = uint32_t(value.number + 0.5);
            return true;
        };
        if (key == "max_texture_dimension") {
            if (!require_number(16, 16384, result.max_texture_dimension)) return false;
        } else if (key == "max_offscreen_dimension") {
            if (!require_number(16, 16384, result.max_offscreen_dimension)) return false;
        } else if (key == "max_bind_groups") {
            if (!require_number(1, 8, result.max_bind_groups)) return false;
        } else if (key == "max_uniform_buffer_binding_size") {
            if (!require_number(64, 1u << 20, result.max_uniform_buffer_binding_size)) return false;
        } else if (key == "max_storage_buffer_binding_size") {
            if (!require_number(64, 1u << 30, result.max_storage_buffer_binding_size)) return false;
        } else if (key == "pipeline_cache_entries") {
            if (!require_number(1, 65536, result.pipeline_cache_entries)) return false;
        } else if (key == "max_shader_diagnostics") {
            if (!require_number(1, 256, result.max_shader_diagnostics)) return false;
        } else {
            if (error) *error = "gpu limits: unknown key '" + key + "'";
            return false;
        }
    }
    out = result;
    return true;
}

GpuLimits load_gpu_limits_file(const std::string& path, std::string* error) {
    GpuLimits limits;
    if (path.empty()) return limits;
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        if (error) *error = "gpu limits: cannot open '" + path + "'";
        return limits;
    }
    std::ostringstream out;
    out << stream.rdbuf();
    GpuLimits parsed;
    std::string parse_error;
    if (!parse_gpu_limits(out.str(), parsed, &parse_error)) {
        if (error) *error = path + ": " + parse_error;
        return limits;
    }
    return parsed;
}

const char* to_string(TextureFormat format) {
    switch (format) {
        case TextureFormat::RGBA8Unorm: return "rgba8unorm";
        case TextureFormat::BGRA8Unorm: return "bgra8unorm";
        case TextureFormat::RGBA16Float: return "rgba16float";
        case TextureFormat::Depth24Plus: return "depth24plus";
        case TextureFormat::Depth32Float: return "depth32float";
    }
    return "unknown";
}

const char* to_string(BlendMode mode) {
    switch (mode) {
        case BlendMode::None: return "none";
        case BlendMode::Alpha: return "alpha";
        case BlendMode::Premultiplied: return "premultiplied";
        case BlendMode::Additive: return "additive";
    }
    return "unknown";
}

const char* to_string(Topology topology) {
    switch (topology) {
        case Topology::TriangleList: return "triangle-list";
        case Topology::LineList: return "line-list";
        case Topology::PointList: return "point-list";
    }
    return "unknown";
}

const char* to_string(VertexFormat format) {
    switch (format) {
        case VertexFormat::Float32: return "float32";
        case VertexFormat::Float32x2: return "float32x2";
        case VertexFormat::Float32x3: return "float32x3";
        case VertexFormat::Float32x4: return "float32x4";
        case VertexFormat::Uint32: return "uint32";
    }
    return "unknown";
}

} // namespace bamboo::gpu
