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

#include <bamboo/components/code_editor/CodeEditorTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo { class Ui; struct Theme; }

namespace bamboo::code_editor::logic { struct EditorState; }

namespace bamboo::code_editor::ui::minimap {

// Builds the right-hand minimap lane for the current frame. Returns an
// invalid Element when the minimap is disabled or auto-hidden (narrow editor),
// so the code viewport takes the full width. Uses the already-resolved
// state.effective_minimap_options.
Element build(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
              const Theme& theme, float editor_width, float editor_height);

// Pointer interception from the editor root's focused-surface callbacks. All
// coordinates are local to the editor root (the callbacks' coordinate space).
// Each returns true when the event belonged to the minimap and must not reach
// the text caret/selection logic.
bool pointer_down(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
                  float local_x, float local_y);
bool pointer_move(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
                  float local_x, float local_y);
bool pointer_up(Ui& ui, const CodeEditorProps& props, logic::EditorState& state);

bool wheel(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
           float dx, float dy);

// Hover tracking for the thumb idle/hover colors. Returns true when the
// pointer is over the minimap lane (so the host's text hover is skipped).
bool hover_move(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
                float local_x, float local_y);
void hover_leave(Ui& ui, logic::EditorState& state);

// In-place scroll follower attached to the editor viewport (Element::on_scroll).
// Moves the already-built thumb and segment rects without rebuilding the tree;
// requests a normal rebuild only when the visible minimap window leaves the
// overscan range the current tree was built for.
void on_viewport_scroll(Ui& ui, const CodeEditorProps& props, logic::EditorState& state,
                        float offset_y, float offset_x, float max_y, float max_x);

} // namespace bamboo::code_editor::ui::minimap
