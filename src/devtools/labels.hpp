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
// Centralised labels for the devtools overlay/diagnostics (the repo has no
// translation layer; new UI/diagnostic strings live here as named constants
// instead of inline literals).

#include <string_view>

namespace bamboo::devtools::labels {

inline constexpr std::string_view kLayoutOverlayButton = "Recuadros";
inline constexpr std::string_view kOverflowLabel = "overflow";
inline constexpr std::string_view kOverflowMarker = "!";
inline constexpr std::string_view kOverflowPrefix = "overflow +";
inline constexpr std::string_view kOverflowSuffix = " px";

} // namespace bamboo::devtools::labels
