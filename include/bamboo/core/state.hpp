#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace bamboo {

// Application state owned by the host, not by the code that draws the UI.
//
// A view runs inside a reloadable module: anything it keeps in a local, a
// static, or a captured signal dies with that module. Values stored here live
// in the window for as long as the window exists, so editing the view and
// reloading keeps sliders, filters and fields where the user left them.
//
// The API is plain data on purpose. A template store would bake every
// instantiation into the module and make swaps depend on layout agreement;
// four typed accessors keep the boundary at strings and numbers.
class State {
public:
    using ChangeHook = std::function<void()>;

    [[nodiscard]] float get_float(std::string_view key, float fallback = 0.0f) const;
    [[nodiscard]] int get_int(std::string_view key, int fallback = 0) const;
    [[nodiscard]] bool get_bool(std::string_view key, bool fallback = false) const;
    [[nodiscard]] std::string get_string(std::string_view key,
                                         std::string_view fallback = {}) const;

    void set_float(std::string_view key, float value);
    void set_int(std::string_view key, int value);
    void set_bool(std::string_view key, bool value);
    void set_string(std::string_view key, std::string_view value);

    [[nodiscard]] bool has(std::string_view key) const;
    void erase(std::string_view key);
    void clear();
    [[nodiscard]] size_t size() const;

    // Installed by the host so a write repaints on its own.
    void on_change(ChangeHook hook) { m_change = std::move(hook); }
    void notify();

private:
    enum class Kind : uint8_t { Float, Int, Bool, String };

    struct Slot {
        Kind kind = Kind::Float;
        double number = 0.0;
        std::string text{};
    };

    Slot& writable(std::string_view key, Kind kind);
    [[nodiscard]] const Slot* readable(std::string_view key, Kind kind) const;

    std::map<std::string, Slot, std::less<>> m_slots;
    ChangeHook m_change{};
};

} // namespace bamboo
