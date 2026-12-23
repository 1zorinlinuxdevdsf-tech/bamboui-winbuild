#pragma once
// app.bamboo.json parser + validation. Used by CMake's bamboo_iconpack tool
// and available at runtime as a fallback when an app does not embed identity.

#include <bamboo/platform/desktop/AppIdentity.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace bamboo::desktop {

struct AppManifest {
    AppIdentity identity;
    std::string source_path;      // manifest path (empty for parse from text)
    std::string base_dir;         // directory icon paths are resolved against
    std::string master_icon_path; // absolute/joined path to the PNG master
    std::string svg_icon_path;    // optional scalable SVG
    std::string symbolic_icon_path; // optional symbolic SVG
    std::vector<int> icon_sizes;  // sorted ascending
};

// Parses and validates the manifest syntax/content (does not read image files).
// `manifest_dir` is the directory relative icon paths resolve against.
bool parse_app_manifest(std::string_view json_text, const std::string& manifest_dir,
                        AppManifest& out, std::string* error = nullptr);

// Reads the file, parses it and verifies referenced icon/SVG files exist.
bool load_app_manifest(const std::string& path, AppManifest& out,
                       std::string* error = nullptr);

// Loads master/SVG contents into `identity.icon` bitmaps/svg; decodes and
// resizes the master PNG to every declared size (requires stb_image).
bool load_manifest_icon(const AppManifest& manifest, AppIdentity& identity,
                        std::string* error = nullptr);

} // namespace bamboo::desktop
