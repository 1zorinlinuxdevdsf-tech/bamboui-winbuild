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

#include <bamboo/effects/PostEffectChain.hpp>

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::effects {

bool PostEffectChain::add(std::string_view effect_id, std::string* error) {
    PostEffectLibrary& lib = library();
    if (lib.size() == 0) lib.load();
    const PostEffectManifest* manifest = lib.find(effect_id);
    if (!manifest) {
        if (error) *error = "post effect chain: unknown effect '" + std::string(effect_id) + "'";
        return false;
    }
    Node node;
    node.effect_id = manifest->id;
    node.manifest = manifest;
    node.params = manifest->default_params;
    m_nodes.push_back(std::move(node));
    return true;
}

void PostEffectChain::clear() { m_nodes.clear(); }

size_t PostEffectChain::pass_count() const {
    size_t total = 0;
    for (const Node& node : m_nodes) {
        if (node.manifest) total += node.manifest->passes.size();
    }
    return total;
}

bool PostEffectChain::set_number(size_t node_index, std::string_view uniform, double value,
                                 std::string* error) {
    if (node_index >= m_nodes.size()) {
        if (error) *error = "post effect chain: node index out of range";
        return false;
    }
    Node& node = m_nodes[node_index];
    if (!node.manifest) return false;
    const PostUniformSpec* spec = node.manifest->find_uniform(uniform);
    if (!spec || spec->type != PostUniformType::Number) {
        if (error) *error = "post effect chain: unknown number uniform '" + std::string(uniform) + "'";
        return false;
    }
    node.params[spec->slot][spec->component] =
        std::clamp(float(value), spec->min_value, spec->max_value);
    return true;
}

bool PostEffectChain::set_color(size_t node_index, std::string_view uniform,
                                std::string_view color, std::string* error) {
    if (node_index >= m_nodes.size()) {
        if (error) *error = "post effect chain: node index out of range";
        return false;
    }
    Node& node = m_nodes[node_index];
    if (!node.manifest) return false;
    const PostUniformSpec* spec = node.manifest->find_uniform(uniform);
    if (!spec || spec->type != PostUniformType::Color) {
        if (error) *error = "post effect chain: unknown color uniform '" + std::string(uniform) + "'";
        return false;
    }
    std::array<float, 4> col{};
    if (!resolve_post_color(color, col)) {
        if (error) *error = "post effect chain: invalid color '" + std::string(color) + "'";
        return false;
    }
    node.params[spec->slot] = col;
    return true;
}

std::vector<PostEffectChain::PassPlan> PostEffectChain::plan() const {
    std::vector<PassPlan> out;
    out.reserve(pass_count());
    for (size_t ni = 0; ni < m_nodes.size(); ++ni) {
        const Node& node = m_nodes[ni];
        if (!node.manifest) continue;
        const size_t count = node.manifest->passes.size();
        for (size_t pi = 0; pi < count; ++pi) {
            PassPlan p;
            p.node_index = ni;
            p.pass_index = pi;
            // A pass may read the original input in addition to the previous
            // pass output; the final pass of the whole chain writes target.
            p.reads_original = true;
            p.writes_target = (ni + 1 == m_nodes.size()) && (pi + 1 == count);
            out.push_back(p);
        }
    }
    return out;
}

Effect make_post_effect(std::string_view effect_id,
                        const std::vector<std::pair<std::string, double>>& numbers,
                        const std::vector<std::pair<std::string, std::string>>& colors,
                        std::string* error) {
    PostEffectLibrary& lib = library();
    if (lib.size() == 0) lib.load();
    const PostEffectManifest* manifest = lib.find(effect_id);
    if (!manifest) {
        const std::string msg = "post effect: unknown effect '" + std::string(effect_id) + "'";
        if (error) *error = msg;
        BAMBOO_ERROR("%s", msg.c_str());
        return Effect{};
    }
    auto params = manifest->default_params;
    for (const auto& [name, value] : numbers) {
        const PostUniformSpec* spec = manifest->find_uniform(name);
        if (!spec || spec->type != PostUniformType::Number) {
            const std::string msg =
                "post effect '" + manifest->id + "': unknown number uniform '" + name + "'";
            if (error) *error = msg;
            BAMBOO_ERROR("%s", msg.c_str());
            return Effect{};
        }
        params[spec->slot][spec->component] =
            std::clamp(float(value), spec->min_value, spec->max_value);
    }
    for (const auto& [name, text] : colors) {
        const PostUniformSpec* spec = manifest->find_uniform(name);
        if (!spec || spec->type != PostUniformType::Color) {
            const std::string msg =
                "post effect '" + manifest->id + "': unknown color uniform '" + name + "'";
            if (error) *error = msg;
            BAMBOO_ERROR("%s", msg.c_str());
            return Effect{};
        }
        std::array<float, 4> col{};
        if (!resolve_post_color(text, col)) {
            const std::string msg = "post effect '" + manifest->id + "': invalid color '" + text + "'";
            if (error) *error = msg;
            BAMBOO_ERROR("%s", msg.c_str());
            return Effect{};
        }
        params[spec->slot] = col;
    }
    Effect effect;
    effect.kind = EffectKind::CustomPost;
    effect.post_effect_id = manifest->id;
    for (int s = 0; s < kPostParamSlots; ++s) {
        for (int c = 0; c < 4; ++c) effect.post_params[s * 4 + c] = params[s][c];
    }
    return effect;
}

} // namespace bamboo::effects
