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

#include "highlight_internal.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include "../syntax/syntax_internal.hpp"

#include <tree_sitter/api.h>

#include <algorithm>
#include <list>
#include <mutex>
#include <unordered_map>

namespace bamboo::markdown::detail {

namespace {

TokenKind token_kind_for_capture(std::string_view name) {
    auto starts = [&](std::string_view p) { return name.substr(0, p.size()) == p; };
    if (starts("comment")) return TokenKind::Comment;
    if (starts("string") || starts("character") || starts("regexp")) return TokenKind::String;
    if (starts("constant.numeric") || starts("number")) return TokenKind::Number;
    if (starts("constant") || starts("boolean") || starts("enummember")) return TokenKind::Constant;
    if (starts("variable.parameter") || starts("parameter")) return TokenKind::Plain;
    if (starts("variable.other.property") || starts("support.type.property-name") ||
        starts("property") || starts("variable.member")) return TokenKind::Property;
    if (starts("variable")) return TokenKind::Plain;
    if (starts("keyword.operator") || starts("operator")) return TokenKind::Operator;
    if (starts("keyword") || starts("storage") || starts("modifier")) return TokenKind::Keyword;
    if (starts("entity.name.function") || starts("support.function") || starts("function") ||
        starts("method")) return TokenKind::Function;
    if (starts("entity.name.class") || starts("type.name") || starts("class") ||
        starts("struct") || starts("interface") || starts("constructor")) return TokenKind::Type;
    if (starts("entity.name.type") || starts("support.type") || starts("type") ||
        starts("predefined")) return TokenKind::Type;
    if (starts("entity.name.tag") || starts("tag")) return TokenKind::Tag;
    if (starts("entity.other.attribute-name") || starts("attribute") || starts("decorator")) {
        return TokenKind::Attribute;
    }
    if (starts("punctuation") || starts("delimiter")) return TokenKind::Punctuation;
    if (starts("markup.heading") || starts("heading")) return TokenKind::Heading;
    if (starts("diff.line_added") || starts("added") || starts("inserted")) return TokenKind::Inserted;
    if (starts("diff.line_deleted") || starts("deleted")) return TokenKind::Deleted;
    return TokenKind::Plain;
}

struct CacheEntry {
    uint64_t key = 0;
    const void* provider = nullptr;
    std::string language;
    std::string code;
    std::vector<Token> tokens;
};

struct TokenCache {
    std::mutex mutex;
    std::list<CacheEntry> lru;
    std::unordered_map<uint64_t, std::list<CacheEntry>::iterator> index;
    static constexpr size_t kMax = 64;
};

TokenCache& token_cache() {
    static TokenCache cache;
    return cache;
}

uint64_t hash_pair(std::string_view language, std::string_view code, const void* provider) {
    uint64_t h = 0xCBF29CE484222325ull;
    auto mix = [&](uint8_t b) {
        h ^= b;
        h *= 0x100000001B3ull;
    };
    for (char c : language) mix(uint8_t(c));
    mix(0xFF);
    for (char c : code) mix(uint8_t(c));
    mix(0xFE);
    const uintptr_t p = reinterpret_cast<uintptr_t>(provider);
    for (size_t i = 0; i < sizeof(p); ++i) mix(uint8_t((p >> (i * 8)) & 0xFF));
    return h;
}

} // namespace

std::vector<Token> highlight_with_provider(const code_editor::SyntaxProvider& provider,
                                           std::string_view language,
                                           std::string_view code) {
    if (language.empty() || code.empty()) return {};
    const code_editor::GrammarHandle grammar = provider.grammar_for(language);
    if (!grammar.parser) return {};
    const auto query_text = provider.query_for(language, "highlights");
    if (!query_text || query_text->empty()) return {};
    const TSLanguage* ts_language = static_cast<const TSLanguage*>(grammar.parser);
    TSParser* parser = ts_parser_new();
    if (!parser) return {};
    if (!ts_parser_set_language(parser, ts_language)) {
        ts_parser_delete(parser);
        return {};
    }
    TSTree* tree = ts_parser_parse_string(parser, nullptr, code.data(),
                                         uint32_t(code.size()));
    if (!tree) {
        ts_parser_delete(parser);
        return {};
    }
    uint32_t error_offset = 0;
    TSQueryError error_type = TSQueryErrorNone;
    TSQuery* query = ts_query_new(ts_language, query_text->data(),
                                  uint32_t(query_text->size()), &error_offset, &error_type);
    std::vector<Token> tokens;
    if (query) {
        TSQueryCursor* cursor = ts_query_cursor_new();
        ts_query_cursor_exec(cursor, query, ts_tree_root_node(tree));
        TSQueryMatch match{};
        uint32_t capture_index = 0;
        while (ts_query_cursor_next_capture(cursor, &match, &capture_index)) {
            if (match.capture_count == 0) break;
            const TSQueryCapture& capture = match.captures[capture_index];
            uint32_t name_len = 0;
            const char* name = ts_query_capture_name_for_id(query, capture.index, &name_len);
            if (!name) continue;
            const uint32_t begin = ts_node_start_byte(capture.node);
            const uint32_t end = ts_node_end_byte(capture.node);
            if (end <= begin || end > code.size()) continue;
            const TokenKind kind = token_kind_for_capture(std::string_view(name, name_len));
            if (kind == TokenKind::Plain) continue;
            tokens.push_back(Token{begin, end, kind});
            if (tokens.size() >= 200000) break;
        }
        ts_query_cursor_delete(cursor);
        ts_query_delete(query);
    }
    ts_tree_delete(tree);
    ts_parser_delete(parser);
    std::sort(tokens.begin(), tokens.end(), [](const Token& a, const Token& b) {
        if (a.begin != b.begin) return a.begin < b.begin;
        return (a.end - a.begin) > (b.end - b.begin);
    });
    return tokens;
}

std::vector<Token> highlight_cached(std::string_view language, std::string_view code,
                                    const code_editor::SyntaxProvider* provider,
                                    const std::vector<MarkdownExtension>& extensions) {
    // Extension highlighters and custom callback are handled by the caller;
    // this cache only covers the built-in lexer and SyntaxProvider paths.
    const uint64_t key = hash_pair(language, code, provider);
    TokenCache& cache = token_cache();
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto it = cache.index.find(key);
        if (it != cache.index.end() && it->second->provider == provider &&
            it->second->language == language && it->second->code == code) {
            cache.lru.splice(cache.lru.begin(), cache.lru, it->second);
            return it->second->tokens;
        }
    }
    std::vector<Token> tokens;
    if (provider) tokens = highlight_with_provider(*provider, language, code);
    if (tokens.empty()) {
        const std::vector<Token> ext = run_extensions_highlighter(language, code, extensions);
        if (!ext.empty()) {
            tokens = ext;
        } else {
            tokens = highlight(language, code);
        }
    }
    {
        std::lock_guard<std::mutex> lock(cache.mutex);
        if (!cache.index.count(key)) {
            CacheEntry entry;
            entry.key = key;
            entry.provider = provider;
            entry.language = std::string(language);
            entry.code = std::string(code);
            entry.tokens = tokens;
            cache.lru.push_front(std::move(entry));
            cache.index[key] = cache.lru.begin();
            while (cache.lru.size() > TokenCache::kMax) {
                cache.index.erase(cache.lru.back().key);
                cache.lru.pop_back();
            }
        }
    }
    return tokens;
}

void clear_highlight_cache() {
    TokenCache& cache = token_cache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    cache.index.clear();
    cache.lru.clear();
}

} // namespace bamboo::markdown::detail
