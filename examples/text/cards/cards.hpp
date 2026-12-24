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
#include <bamboo/bamboo.hpp>

using namespace bamboo;

namespace text_example {

inline constexpr float kCardWidth = 402.0f;
inline constexpr float kCardInner = 378.0f;

// Shared chrome for every card in this window. It lives in its own file so a
// card edit does not drag the shared look through the compiler.

Element card_surface(const Theme& theme);

// Caption text helper
Element caption(Ui& ui, const Theme& theme, const char* value);

// Card declarations
Element media_card(Ui& ui);
Element inputs_card(Ui& ui);
Element slider_card(Ui& ui);
Element panel_card(Ui& ui);
Element buttons_card(Ui& ui);
Element split_card(Ui& ui);
Element shapes_card(Ui& ui);
Element checkbox_card(Ui& ui);
Element switch_card(Ui& ui);
Element contextmenu_card(Ui& ui);
Element shadows_card(Ui& ui);
Element icons_card(Ui& ui);
Element lift_card(Ui& ui);
Element colorpicker_card(Ui& ui);
Element overlay_card(Ui& ui);
Element dragdrop_card(Ui& ui);
Element liquid_glass_card(Ui& ui);
Element liquid_glass_sliders_card(Ui& ui);
Element markdown_card(Ui& ui);
Element markdown_stream_card(Ui& ui);
Element markdown_outline_card(Ui& ui);
Element markdown_editor_card(Ui& ui);
Element markdown_long_card(Ui& ui);
Element code_editor_card(Ui& ui);
Element terminal_card(Ui& ui);
Element grain_card(Ui& ui);
Element border_beam_card(Ui& ui);
Element vibrancy_card(Ui& ui);

// Full-window modal, built only while its state key is open. The view adds it
// next to the root surface, never inside a card.
Element overlay_modal(Ui& ui);

} // namespace text_example