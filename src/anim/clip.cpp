#include <bamboo/anim/AnimClip.hpp>

#include "../json/json.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::anim {

namespace {

using json::Value;

constexpr float kPi = 3.14159265358979323846f;

float clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }

// The easing vocabulary is closed on purpose: a clip names one of these, so a
// new animation never needs new C++.
float ease_value(std::string_view name, float u) {
    u = clamp01(u);
    if (name == "in_cubic") return u * u * u;
    if (name == "out_cubic") {
        const float inverse = 1.0f - u;
        return 1.0f - inverse * inverse * inverse;
    }
    if (name == "in_out_cubic") {
        return u < 0.5f ? 4.0f * u * u * u : 1.0f - std::pow(-2.0f * u + 2.0f, 3.0f) * 0.5f;
    }
    if (name == "out_quint") {
        const float inverse = 1.0f - u;
        return 1.0f - std::pow(inverse, 5.0f);
    }
    if (name == "in_out_sine") {
        return 0.5f - 0.5f * std::cos(u * kPi);
    }
    // Overshoot: the value passes its target and settles back. Baked into the
    // frames, so the runtime still only ever lerps.
    if (name == "out_back") {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        const float x = u - 1.0f;
        return 1.0f + c3 * x * x * x + c1 * x * x;
    }
    return u;
}

std::string string_field(const Value& object, std::string_view key) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::String ? value->string : std::string{};
}

double number_field(const Value& object, std::string_view key, double fallback) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::Number ? value->number : fallback;
}

bool bool_field(const Value& object, std::string_view key, bool fallback) {
    const Value* value = object.get(key);
    return value && value->kind == Value::Kind::Bool ? value->boolean : fallback;
}

float frame_value(const Value& value) {
    return value.kind == Value::Kind::Number ? float(value.number) : 0.0f;
}

std::optional<Clip> failure(std::string* error, std::string message) {
    if (error) *error = std::move(message);
    return std::nullopt;
}

struct Key {
    double at = 0.0; // milliseconds
    std::string ease{};
    std::map<std::string, float, std::less<>> values{};
};

// Sparse keys become the same dense table a dense clip ships with: same
// sampling path, same determinism, one runtime. `duration_override_ms` stretches
// the authored key timeline without changing its shape.
bool bake_keys(Clip& clip, const Value& keys, double duration_override_ms,
               std::string* error) {
    std::vector<Key> parsed;
    parsed.reserve(keys.array.size());
    for (const Value& entry : keys.array) {
        if (entry.kind != Value::Kind::Object) {
            if (error) *error = "every key must be an object";
            return false;
        }
        Key key;
        key.at = number_field(entry, "at", 0.0);
        key.ease = string_field(entry, "ease");
        const Value* values = entry.get("values");
        if (!values || values->kind != Value::Kind::Object) {
            if (error) *error = "every key needs a \"values\" object";
            return false;
        }
        for (const auto& [name, value] : values->object) key.values[name] = frame_value(value);
        parsed.push_back(std::move(key));
    }
    if (parsed.empty()) {
        if (error) *error = "keys is empty";
        return false;
    }
    std::sort(parsed.begin(), parsed.end(),
              [](const Key& a, const Key& b) { return a.at < b.at; });

    const double key_span = parsed.back().at;
    if (key_span <= 0.0) {
        if (error) *error = "the last key must be after 0 ms";
        return false;
    }

    // An explicit duration is authoritative. Scale the key timeline into it so
    // a retuned clip keeps the authored shape instead of clipping the tail.
    const double duration_ms =
        duration_override_ms > 0.0 ? duration_override_ms : key_span;
    const double key_scale = duration_ms / key_span;
    if (key_scale != 1.0) {
        for (Key& key : parsed) key.at *= key_scale;
    }

    // One uniform table for every channel the keys mention, sized by the tick
    // rate so a 120 Hz clip and a 60 Hz screen both sample the same numbers.
    const double seconds = duration_ms / 1000.0;
    const int count = std::max(2, int(std::lround(seconds * double(clip.tick_rate))) + 1);

    std::map<std::string, std::vector<float>, std::less<>> tables;
    for (const Key& key : parsed) {
        for (const auto& [name, unused] : key.values) tables.emplace(name, std::vector<float>());
    }

    for (auto& [name, frames] : tables) {
        frames.resize(size_t(count), 0.0f);
        for (int i = 0; i < count; ++i) {
            const double at = duration_ms * double(i) / double(count - 1);

            // The segment is the pair of keys surrounding this instant; the
            // easing belongs to the key the segment lands on.
            size_t next = 1;
            while (next < parsed.size() && parsed[next].at < at) ++next;
            if (next >= parsed.size()) {
                frames[size_t(i)] =
                    parsed.back().values.count(name) ? parsed.back().values.at(name) : 0.0f;
                continue;
            }

            const Key& from = parsed[next - 1];
            const Key& to = parsed[next];
            const double span = to.at - from.at;
            const float u = span > 0.0 ? float((at - from.at) / span) : 1.0f;
            const float eased = ease_value(to.ease, u);
            const float start = from.values.count(name) ? from.values.at(name) : 0.0f;
            const float end = to.values.count(name) ? to.values.at(name) : 0.0f;
            frames[size_t(i)] = start + (end - start) * eased;
        }
    }

    for (auto& [name, frames] : tables) {
        clip.channels.push_back(Channel{name, std::move(frames)});
    }
    clip.duration = float(count - 1) / float(clip.tick_rate);
    return true;
}

} // namespace

float Channel::sample(float u) const {
    if (frames.empty()) return 0.0f;
    if (frames.size() == 1) return frames.front();
    u = clamp01(u);
    const float position = u * float(frames.size() - 1);
    const size_t index = size_t(position);
    if (index + 1 >= frames.size()) return frames.back();
    const float fraction = position - float(index);
    return frames[index] + (frames[index + 1] - frames[index]) * fraction;
}

std::optional<Clip> parse_clip(std::string_view text, std::string* error) {
    auto document = json::parse(text, error);
    if (!document) return std::nullopt;

    const Value& root = *document;
    if (root.kind != Value::Kind::Object) return failure(error, "clip must be a JSON object");

    Clip clip;
    clip.id = string_field(root, "id");
    clip.scope = string_field(root, "scope");
    clip.target = string_field(root, "target");
    clip.role = string_field(root, "role");
    clip.source = string_field(root, "source");
    clip.tick_rate = int(number_field(root, "tick_rate", 60.0));
    clip.paint_hz = float(number_field(root, "paint_hz", 0.0));
    clip.loop = bool_field(root, "loop", false);

    const bool has_duration = root.get("duration_ms") != nullptr;
    const double duration_ms = number_field(root, "duration_ms", 0.0);
    if (has_duration && !(duration_ms > 0.0)) {
        return failure(error, "\"duration_ms\" must be a positive number of milliseconds");
    }

    if (clip.id.empty()) return failure(error, "\"id\" is required");
    const size_t slash = clip.id.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= clip.id.size()) {
        return failure(error, "\"id\" must look like <scope>/<role>/<name>: " + clip.id);
    }
    if (clip.scope.empty()) {
        clip.scope = clip.id.substr(0, slash);
    } else if (clip.scope != clip.id.substr(0, slash)) {
        return failure(error, "\"scope\" must match the id prefix: " + clip.id);
    }
    if (clip.role.empty()) {
        const size_t end = clip.id.find('/', slash + 1);
        clip.role = clip.id.substr(slash + 1, end == std::string::npos ? end : end - slash - 1);
    }
    if (clip.target.empty()) clip.target = clip.scope == "global" ? "*" : clip.scope;
    if (clip.scope != "global" && clip.target != "*" && clip.target != clip.scope) {
        return failure(error, "a clip owned by \"" + clip.scope +
                                  "\" cannot target \"" + clip.target + "\"");
    }
    if (clip.tick_rate <= 0) return failure(error, "\"tick_rate\" must be positive");
    if (clip.paint_hz < 0.0f)
        return failure(error, "\"paint_hz\" must be zero or positive");

    // Dense tables first, so a clip can ship its channels and still add keys.
    if (const Value* channels = root.get("channels")) {
        if (channels->kind != Value::Kind::Object) {
            return failure(error, "\"channels\" must be an object");
        }
        for (const auto& [name, spec] : channels->object) {
            if (spec.kind != Value::Kind::Object) {
                return failure(error, "channel \"" + name + "\" must be an object");
            }
            const Value* frames = spec.get("frames");
            if (!frames || frames->kind != Value::Kind::Array || frames->array.empty()) {
                return failure(error, "channel \"" + name + "\" needs a non-empty frames array");
            }
            Channel channel;
            channel.name = name;
            channel.frames.reserve(frames->array.size());
            for (const Value& frame : frames->array) channel.frames.push_back(frame_value(frame));
            clip.channels.push_back(std::move(channel));
        }
    }

    if (const Value* keys = root.get("keys")) {
        if (keys->kind != Value::Kind::Array) return failure(error, "\"keys\" must be an array");
        if (!bake_keys(clip, *keys, has_duration ? duration_ms : 0.0, error)) {
            return std::nullopt;
        }
    }

    if (clip.channels.empty()) return failure(error, "clip \"" + clip.id + "\" has no channels");

    if (has_duration) {
        // Explicit duration wins over both dense frames and the key span; the
        // tables are normalized, so stretching is just a playback length.
        clip.duration = float(duration_ms / 1000.0);
    }
    if (clip.duration <= 0.0f) {
        size_t longest = 0;
        for (const Channel& channel : clip.channels) longest = std::max(longest, channel.frames.size());
        if (longest < 2) return failure(error, "clip \"" + clip.id + "\" needs at least two frames");
        clip.duration = float(longest - 1) / float(clip.tick_rate);
    }
    if (clip.duration <= 0.0f) return failure(error, "clip \"" + clip.id + "\" has no duration");

    return clip;
}

} // namespace bamboo::anim
