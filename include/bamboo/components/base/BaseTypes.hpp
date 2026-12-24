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
#include <bamboo/components/scroll/ScrollTypes.hpp>

namespace bamboo::base {

// Owned by the base component: the root surface of a window.
struct BaseProps {
    float padding = 32.0f;
    float gap = 12.0f;
    // Base is a scrolling viewport by default. Turn it off with scroll.enabled
    // or Props{}.set("scroll", false).
    scroll::ScrollProps scroll{};
};

} // namespace bamboo::base
