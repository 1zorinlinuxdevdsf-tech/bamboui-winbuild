---
title: "General transitions, events, and scroll timelines"
group: guides
order: 103
summary: "Cross-frame CSS transitions for any property, lifecycle events with timestamps, and animations driven by scroll()/view() with animation-range."
---

<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->

> 🌐 [Leer en español](../../es/guides/css-timelines-events.md)

# General transitions, events, and scroll timelines

## General transitions

`Element::transition(css)` is no longer limited to hover. The
`CssTransitionRuntime` engine (`include/bamboo/anim/CssTransitionRuntime.hpp`,
`src/anim/css_transition_runtime.cpp`) keeps a `TransitionRun` per stable node
key (`transition_node_key`: `Node::key` or structural path). On
each rebuild the host compares the new target style against the last known
target; if it differs in any animatable property, it starts or interrupts
the transition from the current blended value, with per-property duration, delay,
and timing (`TransitionList`). On frames without rebuild the host samples the
blended style and applies it without reflow when only paint properties
change; if a layout property changes it marks the node dirty and relays out
the subtree.

Hover keeps its historical path (`hover_style` + `Element::transition`
in `advance_hover`), which keeps working unchanged. Nodes with
`hover_style` are excluded from the general runtime to avoid duplicate blends.

## Lifecycle events

`include/bamboo/anim/CssEvents.hpp` defines `CssEventType`:

`animationstart`, `animationiteration`, `animationend`, `animationcancel`,
`transitionrun`, `transitionend`, `transitioncancel`.

Each event carries `key`, `name` (clip or property), `timestamp_ms` from
the runtime clock (the fake clock of `Anim::set_clock` in tests), `elapsed_ms`, and
`iteration`. `CssEventTracker` is a POD state per player that detects boundary
crossings once during sampling: active interval start, each iteration, and end;
`animationcancel` is emitted when a CSS target turns off before finishing.
Scroll timelines do not emit clock events.

Two callback APIs:

- `Anim::set_event_callback(fn)` for global CSS player events.
- `Element::on_animation_event(fn)` to receive events on the node holding
  motion/transition slots.

## Scroll-driven timelines

The v2 parser and converter accept:

- `animation-timeline: scroll()` / `scroll(nearest|root|self [block|inline])`.
- `animation-timeline: view([block|inline])`.
- `animation-range: <start> <end>` with percentages or basic named
  ranges (`cover`, `contain`, `entry`, `exit`, `entry-crossing`,
  `exit-crossing`).

In JSON, `animation.timeline` can be a CSS string
(`"scroll(nearest block)"`, `"view()"`) or an object
`{"type":"scroll","scroller":"nearest","axis":"block"}`; `animation.range`
is a string normalized to `range_start`/`range_end` in `AnimationSpec`
(together with `TimelineSpec`).

The runtime `include/bamboo/anim/CssTimeline.hpp` /
`src/anim/css_timeline.cpp` resolves per-frame progress from the existing
`Frame` scroll state:

- `scroll(...)`: `progress = scroll_offset / scroll_max` (or `offset_x /
  max_x` for `inline`) of the chosen scroll container; with `max = 0`
  progress is 0.
- `view(...)`: visibility of the element rect inside the scroll container
  viewport: `(viewport_bottom - target_top) / (viewport_h +
  target_h)`.
- Raw progress is mapped linearly to `[range_start, range_end]`.

`advance_motion` injects that progress into `CssLayer::timeline_driven` /
`timeline_progress`; `sample_css_layer` applies keyframes with that progress
instead of the clock. No timers or clock are involved: a `scrollTo` or
host `layout::set_scroll_offset()` changes the style on the next
paint-only sample. `CssLayout` layout sampling respects the same
override for scroll-driven layout animations.

Named ranges are approximated by normalized fractions (`cover` 0–1,
`contain` 0.25–0.75, `entry` 0–0.5, `exit` 0.5–1): the complete
named-range model depending on target size is not implemented.

## Honest limits

- General transitions are identified by `Node::key` or by structural path;
  if a component reorders children without stable keys, the transition may restart.
- A node with CSS keyframe animation and general transition at once applies
  the transition blend first and then CSS layers; the general runtime is
  skipped on nodes with active motion keys so as not to overwrite the paint-only sample.
- `animation-timeline: scroll(root)` picks the first child scroll container
  of the root if the root is not scrollable.
- `view()` uses the node's current rect (already offset by `set_scroll_offset`)
  against the container rect; it does not account for paint-only transforms.
