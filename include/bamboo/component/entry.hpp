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
#include <bamboo/component/registry.hpp>

// Every component exposes one C entry point. The generated table
// (build/generated/component_table.cpp) calls it after reading the manifest, so
// the core can load a component it has never heard of.
//
//   BAMBOO_COMPONENT_ENTRY(button, build_button)
//
#define BAMBOO_COMPONENT_ENTRY(id, builder_fn)                                        \
    extern "C" void bamboo_component_entry_##id(::bamboo::ComponentRegistry& registry) { \
        registry.register_builder(#id, builder_fn);                                   \
    }
