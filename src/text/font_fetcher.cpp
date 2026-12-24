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

#include "text_internal.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#if defined(BAMBOO_HAVE_OPENSSL)
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#endif

namespace bamboo::txt {

namespace {

// An ancient UA makes Google Fonts serve plain TTF (FreeType cannot read
// woff2). This is the classic css2 compatibility behavior servers key on.
constexpr const char* kFontUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/534.30";

std::string trim(std::string_view s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

std::string strip_quotes(std::string s) {
    s = trim(s);
    if (s.size() >= 2 &&
        ((s.front() == '\'' && s.back() == '\'') || (s.front() == '"' && s.back() == '"'))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

uint64_t fnv1a(std::string_view text) {
    uint64_t hash = 0xcbf29ce484222325ull;
    for (char c : text) {
        hash ^= uint8_t(c);
        hash *= 0x100000001b3ull;
    }
    return hash;
}

std::string cache_dir() {
    std::filesystem::path base;
    if (const char* xdg = std::getenv("XDG_CACHE_HOME")) {
        base = xdg;
    } else if (const char* home = std::getenv("HOME")) {
        base = std::filesystem::path(home) / ".cache";
    } else {
        base = ".cache";
    }
    return (base / "bamboo" / "fonts").string();
}

struct UrlParts {
    std::string host;
    std::string port = "443";
    std::string path = "/";
};

bool parse_https_url(const std::string& url, UrlParts& out) {
    if (url.rfind("https://", 0) != 0) return false;
    const std::string rest = url.substr(8);
    const size_t slash = rest.find('/');
    const std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    out.path = slash == std::string::npos ? "/" : rest.substr(slash);
    const size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        out.host = authority.substr(0, colon);
        out.port = authority.substr(colon + 1);
    } else {
        out.host = authority;
    }
    return !out.host.empty();
}

bool fetch_https_once(const std::string& url, std::string& out, std::string& redirect_to) {
#if defined(BAMBOO_HAVE_OPENSSL)
    UrlParts parts;
    if (!parse_https_url(url, parts)) {
        BAMBOO_WARN("font fetch: unsupported URL '%s'", url.c_str());
        return false;
    }
    out.clear();
    redirect_to.clear();

    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) return false;
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
    SSL_CTX_set_default_verify_paths(ctx);

    SSL* ssl = SSL_new(ctx);
    BIO* bio = nullptr;
    bool ok = false;
    if (ssl) {
        SSL_set_tlsext_host_name(ssl, parts.host.c_str());
        if (X509_VERIFY_PARAM* param = SSL_get0_param(ssl)) {
            X509_VERIFY_PARAM_set1_host(param, parts.host.c_str(), 0);
        }
        SSL_set_connect_state(ssl);
        BIO* sbio = BIO_new(BIO_f_ssl());
        BIO_set_ssl(sbio, ssl, BIO_CLOSE);
        BIO* conn = BIO_new_connect((parts.host + ":" + parts.port).c_str());
        bio = BIO_push(sbio, conn);
        BIO_set_nbio(bio, 0);
    }
    if (bio && BIO_do_connect(bio) == 1) {
        const std::string request = "GET " + parts.path + " HTTP/1.1\r\nHost: " +
                                    parts.host + "\r\nUser-Agent: " + kFontUserAgent +
                                    "\r\nAccept: */*\r\nConnection: close\r\n\r\n";
        if (BIO_write(bio, request.data(), int(request.size())) ==
            int(request.size())) {
            std::string raw;
            char buffer[16384];
            while (true) {
                const int n = BIO_read(bio, buffer, sizeof(buffer));
                if (n <= 0) break;
                raw.append(buffer, size_t(n));
            }
            const size_t head_end = raw.find("\r\n\r\n");
            if (head_end != std::string::npos) {
                const std::string head = raw.substr(0, head_end);
                if (head.rfind("HTTP/", 0) == 0) {
                    const size_t status_at = head.find(' ');
                    const int status =
                        status_at == std::string::npos
                            ? 0
                            : std::atoi(head.c_str() + status_at + 1);
                    std::string body = raw.substr(head_end + 4);
                    std::string lower_head = head;
                    std::transform(lower_head.begin(), lower_head.end(), lower_head.begin(),
                                   [](unsigned char c) { return char(std::tolower(c)); });
                    if (status == 301 || status == 302 || status == 303 ||
                        status == 307 || status == 308) {
                        const size_t loc = lower_head.find("\nlocation:");
                        if (loc != std::string::npos) {
                            const size_t begin = loc + 10;
                            const size_t end = lower_head.find('\n', begin);
                            redirect_to = trim(head.substr(begin, end - begin));
                        }
                    } else if (status >= 200 && status < 300) {
                        if (lower_head.find("transfer-encoding: chunked") !=
                            std::string::npos) {
                            std::string decoded;
                            size_t at = 0;
                            while (at < body.size()) {
                                const size_t line_end = body.find("\r\n", at);
                                if (line_end == std::string::npos) break;
                                const long chunk_size =
                                    std::strtol(body.c_str() + at, nullptr, 16);
                                if (chunk_size <= 0) break;
                                const size_t begin = line_end + 2;
                                decoded.append(body, begin, size_t(chunk_size));
                                at = begin + size_t(chunk_size) + 2;
                            }
                            out = std::move(decoded);
                        } else {
                            out = std::move(body);
                        }
                        ok = true;
                    }
                }
            }
        }
    }
    if (bio) BIO_free(bio); // BIO_CLOSE releases the SSL* too
    SSL_CTX_free(ctx);
    return ok;
#else
    (void)url;
    (void)out;
    (void)redirect_to;
    return false;
#endif
}

bool fetch_https(const std::string& url, std::string& out) {
    std::string current = url;
    for (int hop = 0; hop < 6; ++hop) {
        std::string redirect;
        if (fetch_https_once(current, out, redirect)) return true;
        if (redirect.empty()) return false;
        if (redirect.rfind("https://", 0) != 0) {
            UrlParts parts;
            if (!parse_https_url(current, parts)) return false;
            if (!redirect.empty() && redirect[0] == '/') {
                redirect = "https://" + parts.host + redirect;
            } else {
                return false;
            }
        }
        current = redirect;
    }
    return false;
}

std::string field_value(const std::string& block, const std::string& field) {
    const size_t at = block.find(field + ":");
    if (at == std::string::npos) return "";
    const size_t begin = at + field.size() + 1;
    const size_t end = block.find(';', begin);
    return trim(block.substr(begin, (end == std::string::npos ? block.size() : end) - begin));
}

} // namespace

namespace {

std::mutex& font_cache_mutex() {
    static std::mutex mutex;
    return mutex;
}

} // namespace

bool resolve_google_font_files(std::string_view css_url_view, bool allow_network,
                               std::vector<std::string>& out_paths) {
    out_paths.clear();
    if (css_url_view.empty()) return false;
    const std::string css_url(css_url_view);
    std::lock_guard<std::mutex> lock(font_cache_mutex());
    const std::string dir = cache_dir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);

    // Cache the CSS response too: otherwise every launch re-downloads the
    // stylesheet before it can even locate the already-cached .ttf faces.
    char css_name[40];
    std::snprintf(css_name, sizeof(css_name), "%016llx.css",
                  static_cast<unsigned long long>(fnv1a(css_url)));
    const std::string css_path = dir + "/" + css_name;
    std::string css;
    {
        std::ifstream in(css_path, std::ios::binary);
        if (in) css.assign(std::istreambuf_iterator<char>(in), {});
    }
    if (css.empty()) {
        if (!allow_network) return false;
        if (!fetch_https(css_url, css) || css.empty()) {
            BAMBOO_WARN("font fetch: could not download %s", css_url.c_str());
            return false;
        }
        const std::string tmp = css_path + ".tmp";
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (out) {
            out.write(css.data(), std::streamsize(css.size()));
            out.close();
            std::filesystem::rename(tmp, css_path, ec);
        }
    }

    bool missing = false;
    size_t at = 0;
    while (true) {
        const size_t block_at = css.find("@font-face", at);
        if (block_at == std::string::npos) break;
        const size_t open = css.find('{', block_at);
        const size_t close = open == std::string::npos ? std::string::npos
                                                       : css.find('}', open);
        if (open == std::string::npos || close == std::string::npos) break;
        const std::string block = css.substr(open, close - open);
        at = close + 1;

        const std::string src = field_value(block, "src");
        const size_t url_at = src.find("url(");
        if (url_at == std::string::npos) continue;
        const size_t url_begin = url_at + 4;
        const size_t url_end = src.find(')', url_begin);
        if (url_end == std::string::npos) continue;
        const std::string font_url =
            strip_quotes(trim(src.substr(url_begin, url_end - url_begin)));
        if (font_url.find(".ttf") == std::string::npos) {
            continue; // woff2 etc.: FreeType cannot consume them
        }

        char name_buf[32];
        std::snprintf(name_buf, sizeof(name_buf), "%016llx.ttf",
                      static_cast<unsigned long long>(fnv1a(font_url)));
        const std::string path = dir + "/" + name_buf;
        if (!std::filesystem::exists(path, ec)) {
            if (!allow_network) {
                missing = true;
                continue;
            }
            std::string bytes;
            if (!fetch_https(font_url, bytes) || bytes.empty()) {
                BAMBOO_WARN("font fetch: could not download %s", font_url.c_str());
                missing = true;
                continue;
            }
            const std::string tmp = path + ".tmp";
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out) {
                missing = true;
                continue;
            }
            out.write(bytes.data(), std::streamsize(bytes.size()));
            out.close();
            std::filesystem::rename(tmp, path, ec);
            if (!std::filesystem::exists(path, ec)) {
                missing = true;
                continue;
            }
        }
        out_paths.push_back(path);
    }
    return !missing && !out_paths.empty();
}

bool load_google_fonts(std::string_view css_url) {
    std::vector<std::string> paths;
    if (!resolve_google_font_files(css_url, true, paths)) return false;
    bool loaded_any = false;
    for (const std::string& path : paths) {
        if (load_font_file(path)) loaded_any = true;
    }
    return loaded_any;
}

} // namespace bamboo::txt
