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
