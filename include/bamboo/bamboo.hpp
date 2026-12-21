#pragma once
// BamboUI umbrella header.
//
//   #include <bamboo/bamboo.hpp>
//   using namespace bamboo;
//
//   Element view(Ui& ui) {
//     return div().flex_col().gap_3().p_6()
//       .child(ui.components().create("text", ui, Props{}.set("value", "Hello, BamboUI")));
//   }
//
// Components are folders discovered at build time. This umbrella stays generic:
// include a component's public header only when you need its typed API or logic.

#include <bamboo/anim/Motion.hpp>
#include <bamboo/component/entry.hpp>
#include <bamboo/component/manifest.hpp>
#include <bamboo/component/props.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/events.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/core/shortcuts.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/layout.hpp>
#include <bamboo/ui/signal.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/scroll.hpp>
#include <bamboo/ui/theme.hpp>
#include <bamboo/ui/units.hpp>
