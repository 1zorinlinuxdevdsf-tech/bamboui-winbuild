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

#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace bamboo::markdown::detail {

struct Utf8Char {
    uint32_t cp = 0xFFFD;
    size_t len = 1;
    bool valid = false;
};

Utf8Char decode_utf8(std::string_view s, size_t i);
// Encodes a Unicode scalar value; invalid scalars and surrogates become U+FFFD.
void append_utf8(std::string& out, uint32_t cp);
bool is_unicode_scalar(uint32_t cp);
bool is_surrogate(uint32_t cp);

// Unicode simple lowercase / full case fold (generated data tables).
std::string unicode_lower(std::string_view text);
std::string unicode_casefold(std::string_view text);
bool unicode_is_word(uint32_t cp);
bool unicode_is_space(uint32_t cp);

// HTML5 named and numeric character references. Returns false when the
// reference is malformed or unknown; on success advances i past ';'.
bool decode_entity(std::string_view s, size_t& i, std::string& out);

// Percent-decodes a URL component (used by data: SVG/loader helpers). Invalid
// escapes are preserved unchanged.
std::string percent_decode(std::string_view text);
std::string base64_decode(std::string_view text);

} // namespace bamboo::markdown::detail
