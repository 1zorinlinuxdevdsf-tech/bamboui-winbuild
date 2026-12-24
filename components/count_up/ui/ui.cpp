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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
namespace {
using namespace bamboo;
Element build_count_up(Ui& ui, const Props& p) {
    countup::CountUpProps props;
    props.name = p.string("name", props.name);
    props.from = p.number("from", props.from);
    props.to = p.number("to", props.to);
    props.direction = p.string("direction", props.direction);
    props.delay = float(p.number("delay", props.delay));
    props.duration = float(p.number("duration", props.duration));
    props.start_when = p.boolean("start_when", props.start_when);
    props.separator = p.string("separator", props.separator);
    props.prefix = p.string("prefix", props.prefix);
    props.suffix = p.string("suffix", props.suffix);
    props.mode = p.string("mode", props.mode);
    props.easing = p.string("easing", props.easing);
    props.decimals = int(p.number("decimals", props.decimals));
    props.format = p.string("format", props.format);
    props.trigger = p.string("trigger", props.trigger);
    props.replay_on_hover = p.boolean("replay_on_hover", props.replay_on_hover);
    props.value = p.number("value", props.value);
    props.size = float(p.number("size", props.size));
    props.bold = p.boolean("bold", props.bold);
    props.color = p.string("color", props.color);
    props.auto_play = p.boolean("auto_play", props.auto_play);
    return countup::build(props, ui);
}
}
BAMBOO_COMPONENT_ENTRY(count_up, build_count_up)
