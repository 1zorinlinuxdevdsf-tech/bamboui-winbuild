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
#include <bamboo/ui/element.hpp>
#include <functional>
#include <string>

namespace bamboo {
class Ui;
}

namespace bamboo::titlebar {

struct TitlebarProps {
    std::string title = "BamboUI";
    float height = 36.0f;
    bool show_minimize = true;
    bool show_maximize = true;
    bool show_close = true;
    std::string background{};
    std::string text_color{};
    // Optional app-chrome slots. The engine provides the bar, its drag
    // surface and the window controls only; everything visual on the left
    // (e.g. the app's menu button and title) is supplied by the app through
    // render_left, and a centred widget (selector, search) through
    // render_center. Interactive children receive the pointer before the
    // window drag region, so they stay usable.
    std::function<bamboo::Element(bamboo::Ui&)> render_left{};
    std::function<bamboo::Element(bamboo::Ui&)> render_center{};
};

} // namespace bamboo::titlebar