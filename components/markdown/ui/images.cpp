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

// Block images: sandboxed local paths, SVG, data: URL (SVG only built in),
// host async loader, bounded result cache, size/pixel policy, fixed portrait
// sizing, alt/error/loading placeholders and title captions. Remote URLs and
// non-SVG data payloads never block the UI thread: they go through
// ViewProps::image_loader or render a safe placeholder.

#include "MarkdownUi.hpp"
#include "../logic/MarkdownLogic.hpp"
#include "../syntax/unicode.hpp"
#include <bamboo/components/tooltip/TooltipApi.hpp>

#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <cctype>
#include <list>
#include <mutex>
#include <unordered_map>

namespace bamboo::markdown::ui {

namespace {

using detail::append_utf8;
using detail::base64_decode;
using detail::percent_decode;

struct ImageCacheEntry {
    std::string key;
    ImageResult result;
};

struct ImageCache {
    std::mutex mutex;
    std::list<ImageCacheEntry> lru;
    std::unordered_map<std::string, std::list<ImageCacheEntry>::iterator> index;
    static constexpr size_t kMax = 128;
};

ImageCache& image_cache() {
    static ImageCache cache;
    return cache;
}

std::string lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool starts_scheme(std::string_view src, std::string_view prefix) {
    return src.size() >= prefix.size() &&
           lower_copy(src.substr(0, prefix.size())) == prefix;
}

bool is_remote_src(std::string_view src) {
    return starts_scheme(src, "http://") || starts_scheme(src, "https://") ||
           starts_scheme(src, "ftp://");
}

bool has_nul(std::string_view s) { return s.find('\0') != std::string_view::npos; }

bool svg_like(std::string_view text) {
    const std::string_view t = [&] {
        size_t i = 0;
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' ||
                                   text[i] == '\r')) ++i;
        return text.substr(i);
    }();
    return t.rfind("<svg", 0) == 0 || t.rfind("<?xml", 0) == 0;
}

ImageResult blocked_result(std::string reason) {
    ImageResult r;
    r.status = ImageResult::Status::Error;
    r.error = std::move(reason);
    return r;
}

bool decode_data_url(std::string_view src, const ImageLimits& limits, ImageResult& out) {
    if (src.size() > limits.max_data_bytes) {
        out = blocked_result("data URL exceeds size limit");
        return false;
    }
    const size_t comma = src.find(',');
    if (comma == std::string_view::npos) {
        out = blocked_result("malformed data URL");
        return false;
    }
    std::string meta = lower_copy(src.substr(5, comma - 5));
    const bool base64 = meta.find(";base64") != std::string::npos;
    const size_t semi = meta.find(';');
    const std::string mime = semi == std::string::npos ? meta : meta.substr(0, semi);
    const std::string_view payload = src.substr(comma + 1);
    std::string decoded = base64 ? base64_decode(payload) : percent_decode(payload);
    if (decoded.size() > limits.max_data_bytes) {
        out = blocked_result("decoded data URL exceeds size limit");
        return false;
    }
    if (mime == "image/svg+xml" || svg_like(decoded)) {
        if (!limits.allow_svg) {
            out = blocked_result("SVG disabled by policy");
            return false;
        }
        int w = 0, h = 0;
        if (!detail::svg_dimensions(decoded, w, h)) {
            w = 300;
            h = 150;
        }
        if (w > limits.max_width || h > limits.max_height ||
            int64_t(w) * int64_t(h) > limits.max_pixels) {
            out = blocked_result("image dimensions exceed limits");
            return false;
        }
        out.status = ImageResult::Status::Ready;
        out.svg = std::move(decoded);
        out.width = w;
        out.height = h;
        return true;
    }
    out = blocked_result("unsupported data URL type");
    return false;
}

ImageResult load_image(Ctx& ctx, const Inline& n) {
    const ImageLimits& limits = ctx.props.image_limits;
    const SecurityOptions& security = ctx.props.security;
    const std::string& raw_src = n.href;
    ImageRequest request;
    request.src = raw_src;
    if (raw_src.empty() || has_nul(raw_src)) return blocked_result("empty or invalid image src");

    bool remote = is_remote_src(raw_src);
    bool data = starts_scheme(raw_src, "data:");
    std::string resolved;
    if (ctx.props.resolve_image) {
        resolved = ctx.props.resolve_image(raw_src);
        if (resolved.empty()) return blocked_result("image resolver returned no path");
        if (has_nul(resolved)) return blocked_result("invalid resolved path");
        remote = is_remote_src(resolved);
        data = starts_scheme(resolved, "data:");
    } else if (remote || data) {
        resolved = raw_src;
    } else {
        resolved = resolve_sandbox_path(ctx.props.base_path, raw_src, security);
        if (resolved.empty()) return blocked_result("image path escapes base_path policy");
    }
    request.resolved_path = resolved;
    request.remote = remote;
    request.data = data;
    request.file = !remote && !data;

    // Cache key covers the request, sandbox and limits so policy changes
    // invalidate entries; ready results only (pending/errors retry).
    std::string cache_key = raw_src + "\x1f" + resolved + "\x1f" +
                            (remote ? "r" : data ? "d" : "f");
    cache_key += ctx.props.image_loader ? ctx.props.image_loader.target_type().name() : "";
    cache_key += std::to_string(limits.max_file_bytes) + ":" +
                 std::to_string(limits.max_data_bytes) + ":" +
                 std::to_string(limits.max_width) + ":" +
                 std::to_string(limits.max_height) + ":" +
                 std::to_string(limits.max_pixels) + ":" +
                 (limits.allow_svg ? "s" : "-") + (limits.allow_remote ? "R" : "-") +
                 (limits.allow_data ? "D" : "-");

    {
        ImageCache& cache = image_cache();
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto it = cache.index.find(cache_key);
        if (it != cache.index.end()) {
            cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
            return it->second->result;
        }
    }

    auto store_ready = [&](ImageResult result) {
        if (result.status != ImageResult::Status::Ready) return result;
        ImageCache& cache = image_cache();
        std::lock_guard<std::mutex> lock(cache.mutex);
        if (!cache.index.count(cache_key)) {
            cache.lru.push_front(ImageCacheEntry{cache_key, result});
            cache.index[cache_key] = cache.lru.begin();
            while (cache.lru.size() > ImageCache::kMax) {
                cache.index.erase(cache.lru.back().key);
                cache.lru.pop_back();
            }
        }
        return result;
    };

    if (ctx.props.image_loader) {
        if (remote && !limits.allow_remote) return blocked_result("remote images disabled by policy");
        if (data && !limits.allow_data) return blocked_result("data images disabled by policy");
        if (!remote && !data && !limits.allow_local_files) {
            return blocked_result("local images disabled by policy");
        }
        ImageResult result = ctx.props.image_loader(request);
        if (result.status == ImageResult::Status::Ready) {
            if (result.width <= 0 || result.height <= 0) {
                if (!result.path.empty()) {
                    int w = 0, h = 0;
                    if (detail::image_size(result.path, w, h)) {
                        result.width = w;
                        result.height = h;
                    }
                }
            }
            if (result.width > limits.max_width || result.height > limits.max_height ||
                int64_t(result.width) * int64_t(result.height) > limits.max_pixels) {
                return blocked_result("image dimensions exceed limits");
            }
            if (result.width <= 0) result.width = 640;
            if (result.height <= 0) result.height = 400;
            return store_ready(std::move(result));
        }
        return result;
    }

    if (remote) {
        return blocked_result(limits.allow_remote ? "no remote image loader installed"
                                                  : "remote images disabled by policy");
    }
    if (data) {
        if (!limits.allow_data) return blocked_result("data images disabled by policy");
        ImageResult result;
        if (!decode_data_url(raw_src, limits, result)) return result;
        return store_ready(std::move(result));
    }
    if (!limits.allow_local_files) return blocked_result("local images disabled by policy");
    const std::string ext = [&] {
        const size_t dot = resolved.find_last_of('.');
        if (dot == std::string::npos) return std::string();
        return lower_copy(resolved.substr(dot + 1));
    }();
    const bool svg_ext = ext == "svg" || ext == "svgz";
    if (svg_ext) {
        if (!limits.allow_svg) return blocked_result("SVG disabled by policy");
        const uint64_t size = detail::file_size_bytes(resolved);
        if (size == 0) return blocked_result("missing image file");
        if (size > limits.max_file_bytes) return blocked_result("image file exceeds size limit");
        std::string svg;
        if (!detail::read_text_limited(resolved, limits.max_file_bytes, svg)) {
            return blocked_result("cannot read SVG");
        }
        if (!svg_like(svg)) return blocked_result("not an SVG file");
        int w = 0, h = 0;
        if (!detail::svg_dimensions(svg, w, h)) {
            w = 300;
            h = 150;
        }
        if (w > limits.max_width || h > limits.max_height ||
            int64_t(w) * int64_t(h) > limits.max_pixels) {
            return blocked_result("image dimensions exceed limits");
        }
        ImageResult result;
        result.status = ImageResult::Status::Ready;
        result.path = resolved;
        result.svg = std::move(svg);
        result.width = w;
        result.height = h;
        return store_ready(std::move(result));
    }
    const uint64_t size = detail::file_size_bytes(resolved);
    if (size == 0) return blocked_result("missing image file");
    if (size > limits.max_file_bytes) return blocked_result("image file exceeds size limit");
    int w = 0, h = 0;
    if (!detail::image_size(resolved, w, h)) return blocked_result("unknown image format");
    if (w > limits.max_width || h > limits.max_height ||
        int64_t(w) * int64_t(h) > limits.max_pixels) {
        return blocked_result("image dimensions exceed limits");
    }
    ImageResult result;
    result.status = ImageResult::Status::Ready;
    result.path = resolved;
    result.width = w;
    result.height = h;
    return store_ready(std::move(result));
}

Element placeholder_image(const Ctx& ctx, const Inline& n, const ImageResult& result) {
    const bool blocked = result.error.find("policy") != std::string::npos ||
                         result.error.find("disabled") != std::string::npos;
    const bool pending = result.status == ImageResult::Status::Pending;
    Element box = col().w(pct(100.0f)).items_center().gap(4.0f).rounded(ctx.theme.radius_md)
                      .border(1.0f, ctx.border).bg(with_alpha(ctx.surface, 0.5f))
                      .py(ctx.size * 1.4f).px(ctx.size);
    Element glyph = text(pending ? "\u2026" : "\u25A3");
    glyph.text_size(ctx.size * 1.5f).text_color(ctx.muted).text_selectable(false)
        .disable_cursor(Cursor::IBeam);
    box.child(std::move(glyph));
    Element alt = text(n.text.empty() ? n.href : n.text);
    alt.text_size(ctx.size * 0.9f).font_family(ctx.family).text_color(ctx.muted)
        .text_align(TextAlign::Center).text_selectable(ctx.props.selectable);
    if (!ctx.props.selectable) alt.disable_cursor(Cursor::IBeam);
    box.child(std::move(alt));
    if (!n.title.empty() && n.title != n.text) {
        Element title = text(n.title);
        title.text_size(ctx.size * 0.8f).font_family(ctx.family).text_color(ctx.muted)
            .text_align(TextAlign::Center).text_selectable(ctx.props.selectable);
        box.child(std::move(title));
    }
    if (!result.error.empty() || pending || blocked) {
        const std::string msg = pending ? label(ctx, "image_loading")
                                        : blocked ? label(ctx, "image_blocked")
                                                  : label(ctx, "image_unavailable");
        Element note = text(msg);
        note.text_size(ctx.size * 0.76f).font_family(ctx.family).text_color(ctx.muted)
            .text_align(TextAlign::Center).text_selectable(false).disable_cursor(Cursor::IBeam);
        box.child(std::move(note));
    }
    return box;
}

} // namespace

bool is_image_target(std::string_view target) {
    static constexpr std::string_view kImageExts[] = {
        "png", "jpg", "jpeg", "gif", "webp", "bmp", "svg", "svgz", "avif", "ico", "tif", "tiff"
    };
    const size_t dot = target.find_last_of('.');
    if (dot == std::string_view::npos) return false;
    const std::string ext = lower_copy(target.substr(dot + 1));
    for (std::string_view candidate : kImageExts) {
        if (ext == candidate) return true;
    }
    return false;
}

Element image_block(Ctx& ctx, const Inline& n) {
    ImageResult result = load_image(ctx, n);
    if (result.status != ImageResult::Status::Ready) {
        Element holder = col().w(pct(100.0f)).items_center();
        Element box = placeholder_image(ctx, n, result);
        if (ctx.props.parts.image) ctx.props.parts.image(box);
        holder.child(std::move(box));
        return holder;
    }
    const float w = float(std::max(1, result.width));
    const float h = float(std::max(1, result.height));
    const float aspect = w / h;
    const float max_h = 460.0f;
    float avail_w = ctx.props.typography.max_width > 0.0f ? ctx.props.typography.max_width
                                                           : ctx.ui.width();
    if (!(avail_w > 0.0f)) avail_w = 640.0f;

    Element holder = col().w(pct(100.0f)).items_center().gap(4.0f);
    Element media;
    const std::string image_key = ctx.key + "#img:" + std::to_string(ctx.index++) + ":" + n.href;
    if (!result.svg.empty()) {
        media = div().icon_svg(result.svg).rounded(ctx.theme.radius_md)
                    .border(1.0f, with_alpha(ctx.border, 0.6f));
    } else if (result.rgba && result.rgba->size() >= size_t(4 * result.width * result.height)) {
        media = div().image_rgba(result.rgba, result.width, result.height,
                                 uint64_t(std::hash<std::string>{}(image_key)))
                    .image_key(image_key)
                    .image_fit(ImageFit::Contain).rounded(ctx.theme.radius_md)
                    .border(1.0f, with_alpha(ctx.border, 0.6f));
    } else {
        media = div().image_path(result.path).image_key(image_key)
                    .image_fit(ImageFit::Contain).rounded(ctx.theme.radius_md)
                    .border(1.0f, with_alpha(ctx.border, 0.6f));
    }
    // Correct portrait sizing: cap by both max height and available width,
    // deriving width from the aspect ratio (never the old fixed 640 px).
    if (aspect >= 1.0f) {
        media.w(pct(100.0f)).aspect_ratio(aspect).max_h(px(max_h));
    } else {
        const float height = std::min(max_h, avail_w / aspect);
        media.h(px(std::max(1.0f, height))).aspect_ratio(aspect).max_w(pct(100.0f));
    }
    if (ctx.props.parts.image) ctx.props.parts.image(media);
    if (!n.title.empty()) {
        tooltip::TooltipProps tip;
        tip.value = n.title;
        tip.size = ctx.size * 0.8f;
        tip.compact = true;
        tooltip::attach(ctx.ui, media, tip, 0.0f, 8.0f);
    }
    holder.child(std::move(media));
    const std::string caption = !n.title.empty() ? n.title : std::string();
    if (!caption.empty()) {
        Element cap = text(caption);
        cap.text_size(ctx.size * 0.82f).font_family(ctx.family).text_color(ctx.muted)
            .text_align(TextAlign::Center).text_wrap(TextWrap::Wrap)
            .text_selectable(ctx.props.selectable);
        if (!ctx.props.selectable) cap.disable_cursor(Cursor::IBeam);
        if (ctx.props.parts.image_caption) ctx.props.parts.image_caption(cap);
        holder.child(std::move(cap));
    }
    return holder;
}

} // namespace bamboo::markdown::ui
