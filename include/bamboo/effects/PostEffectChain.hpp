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
// Programmatic chain of post-process effect manifests (passes flattened with
// ping-pong plan) and the helper that packs a manifest into Element's Effect
// API (EffectKind::CustomPost).

#include <bamboo/components/effects/EffectsApi.hpp>
#include <bamboo/effects/PostEffectLibrary.hpp>
#include <bamboo/ui/element.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::effects {

class PostEffectChain {
public:
    struct Node {
        std::string effect_id{};
        const PostEffectManifest* manifest = nullptr;
        std::array<std::array<float, 4>, kPostParamSlots> params{};
    };
    struct PassPlan {
        size_t node_index = 0;
        size_t pass_index = 0;
        bool reads_original = false;
        bool writes_target = false;
    };

    bool add(std::string_view effect_id, std::string* error = nullptr);
    void clear();
    [[nodiscard]] size_t size() const { return m_nodes.size(); }
    [[nodiscard]] size_t pass_count() const;
    [[nodiscard]] const std::vector<Node>& nodes() const { return m_nodes; }
    bool set_number(size_t node_index, std::string_view uniform, double value,
                    std::string* error = nullptr);
    bool set_color(size_t node_index, std::string_view uniform, std::string_view color,
                   std::string* error = nullptr);
    // Ping-pong execution plan: pass i writes alternate texture; final pass
    // of the last node writes the destination target; each pass may read the
    // original input texture alongside the previous pass output.
    [[nodiscard]] std::vector<PassPlan> plan() const;

private:
    std::vector<Node> m_nodes{};
};

// Packs a manifest + uniform overrides into an Effect ready for
// Element::effect (or effects::post_process). Returns EffectKind::None and
// logs/reports an error when the id or a uniform is unknown.
Effect make_post_effect(std::string_view effect_id,
                        const std::vector<std::pair<std::string, double>>& numbers = {},
                        const std::vector<std::pair<std::string, std::string>>& colors = {},
                        std::string* error = nullptr);

} // namespace bamboo::effects
