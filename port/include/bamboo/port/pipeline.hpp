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
// web -> native pipeline: HTML + CSS -> IR + coverage report.

#include <bamboo/port/ir.hpp>
#include <bamboo/port/registry.hpp>
#include <bamboo/port/report.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::port {

struct PortResult {
    std::optional<IRNode> root;
    Report report;
};

// Resolves <link rel="stylesheet" href="..."> to file contents. Returning
// nullopt leaves the sheet unbundled and reported as a note.
using SheetLoader = std::function<std::optional<std::string>(std::string_view href)>;

PortResult port_document(std::string_view html, const std::vector<std::string>& stylesheets,
                         const Registry& registry, const SheetLoader& loader = {});

// Rewrites remote image URLs in the IR to files under `assets_dir` with the
// same file name, so a ported page can use images a fetch script downloaded.
// Returns how many URLs found a local file. Nothing is downloaded here.
int map_remote_assets(IRNode& root, const std::string& assets_dir);

// Reads local image headers (PNG/JPEG/GIF/SVG) and fills missing dimensions or
// an aspect ratio, the way a browser derives an <img>'s intrinsic size. Call
// after map_remote_assets so the paths are local.
void apply_image_intrinsics(IRNode& root);

} // namespace bamboo::port
