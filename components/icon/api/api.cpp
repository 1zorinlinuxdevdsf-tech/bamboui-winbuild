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

#include <bamboo/components/icon/IconApi.hpp>

#include <bamboo/components/icon/IconLogic.hpp>
#include <bamboo/components/icon/IconSyntax.hpp>

#include <string_view>

namespace bamboo::icon {

namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\n' || value.front() == '\r')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\n' || value.back() == '\r')) {
        value.remove_suffix(1);
    }
    return value;
}

} // namespace

IconBuilder::IconBuilder(std::string_view name) { m_props.name.assign(name); }

IconBuilder::IconBuilder(Icon icon) : IconBuilder(icon.name) { m_props.path.assign(icon.path); }

IconBuilder& IconBuilder::size(float px) {
    m_props.size = px;
    return *this;
}

IconBuilder& IconBuilder::color(std::string_view value) {
    m_props.color.assign(value);
    return *this;
}

Element IconBuilder::build() const { return icon::build(m_props); }

IconBuilder set(Icon icon) { return IconBuilder(icon); }
IconBuilder set(std::string_view name) { return IconBuilder(name); }

Element build(const IconProps& props) {
    const IconProps values = logic::resolve(props);
    const std::string_view name = trim(values.name);

    std::string svg;
    if (!name.empty() && name.front() == '<') {
        svg.assign(name);
    } else {
        // Generated handles carry their own asset path. Read one file instead
        // of discovering every package in node_modules just to find one icon.
        if (!values.path.empty()) svg = icons::read_svg(values.path);
        if (svg.empty()) {
            if (const std::string* found = icons::IconPack::instance().find(name)) {
                svg = *found;
            }
        }
        if (svg.empty()) svg = icons::missing_svg();
    }

    Element root = div();
    syntax::apply(root, values);
    root.icon_svg(std::move(svg));
    return root;
}

Props to_props(const IconProps& props) {
    Props out;
    out.set("name", props.name);
    out.set("size", double(props.size));
    out.set("color", props.color);
    return out;
}

std::size_t load_node_modules(std::string_view root) {
    return icons::IconPack::instance().load_node_modules(root);
}

std::size_t load_directory(std::string_view directory, std::string_view prefix) {
    return icons::IconPack::instance().load_directory(directory, prefix);
}

} // namespace bamboo::icon
