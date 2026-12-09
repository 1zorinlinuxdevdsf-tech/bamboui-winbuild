#pragma once
#include <bamboo/component/registry.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

// Watches `components/<id>/data/component.json` on disk and re-reads a manifest
// into the registry when its content changes.
//
// The manifest is data, so it reloads without rebuilding: props defaults and
// the role → clip bindings take effect on the next build. Identity is not data —
// a manifest never adds or removes a component, because its builder lives in
// the binary. A malformed edit keeps the last good manifest and is reported
// once; the next save is tried again.
class ManifestWatcher {
public:
    // Root of the `components/` tree. An empty root looks under the current
    // directory and next to (and one level above) the executable, which is how
    // a checkout is found when the window runs from build/.
    void set_root(std::string_view components_root);

    void attach(ComponentRegistry& registry);

    // The first poll only records the baseline: the embedded manifests were
    // generated from these same files at build time. Later polls apply changes.
    // `force` skips the 250 ms throttle.
    bool poll(bool force = false);

    [[nodiscard]] bool watching() const { return !m_roots.empty(); }
    void clear();

private:
    struct File {
        std::string path;
        std::string folder;
        std::string text;
        std::string hash;
    };

    [[nodiscard]] std::vector<File> scan() const;

    ComponentRegistry* m_registry = nullptr;
    std::vector<std::filesystem::path> m_roots;
    std::map<std::string, std::string, std::less<>> m_hashes;
    bool m_primed = false;
    double m_last_poll = 0.0;
};

} // namespace bamboo
