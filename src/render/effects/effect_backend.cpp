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

#include "../renderer.hpp"

namespace bamboo::render {

// Barrier dispatch lives here so the generic machinery in renderer.cpp (paint
// order, the scene target, segment drawing) never knows which effect it is
// running. A new backdrop effect adds its EffectKind, an execute_*_op in its
// own folder under src/render/effects/, and one case below.
void Renderer::execute_effect_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                 const wgpu::BindGroup& globals_bg, float scale) {
    ensure_effect_pipelines();
    switch (op.kind) {
        case EffectKind::Blur:
            execute_blur_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::LiquidGlass:
            execute_liquid_glass_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::Grain:
            execute_grain_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::BorderBeam:
            execute_border_beam_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::Vibrancy:
            // Same blur pass; the composite applies the colour grade/tint.
            execute_blur_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::ContentFilter:
        case EffectKind::BackdropFilter:
            execute_filter_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::CustomSurface:
            execute_custom_surface_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::CustomPost:
            execute_custom_post_op(op, encoder, globals_bg, scale);
            break;
        case EffectKind::None:
        default:
            break;
    }
}

} // namespace bamboo::render
