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
#include <bamboo/components/base/BaseApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace {

bamboo::Element build_base(bamboo::Ui&, const bamboo::Props& props) {
    bamboo::base::BaseProps values;
    values.padding = static_cast<float>(props.number("padding", values.padding));
    values.gap = static_cast<float>(props.number("gap", values.gap));
    values.scroll = bamboo::scroll::from_props(props, values.scroll);
    return bamboo::base::build(values);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(base, build_base)
