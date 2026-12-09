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
