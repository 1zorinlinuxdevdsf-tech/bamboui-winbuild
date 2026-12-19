#pragma once
#include <cstring>
#include <functional>
#include <type_traits>
#include <utility>

namespace bamboo {

// Base of every reactive cell. Binding records keep a pointer to the cell so
// the host can route a write to the retained nodes that depend on it instead
// of rebuilding the whole tree. The pointer is stable while the Signal object
// lives (it must outlive the nodes/bindings that reference it).
class SignalBase {
public:
    SignalBase() = default;
    virtual ~SignalBase() = default;
    SignalBase(const SignalBase&) = default;
    SignalBase& operator=(const SignalBase&) = default;
};

// Minimal reactive cell. Reading never allocates; writing a new value notifies
// the host. A host with retained bindings inspects the source pointer to
// update only the nodes bound to this cell; hosts without that support (and
// builds/tests) fall back to the classic "something changed, repaint" hook.
class SignalHook {
public:
    static void install(std::function<void()> fn);
    // Source-aware hook installed by App::run(). Receives the Signal that
    // changed; returns nothing, the host decides between retained update and
    // full rebuild. When no source hook is installed, notify(source) falls back
    // to the legacy hook above.
    static void install_source(std::function<void(const SignalBase*)> fn);
    static void notify();
    static void notify(const SignalBase* source);
};

template <class T>
class Signal : public SignalBase {
public:
    Signal() = default;
    Signal(T value) : m_value(std::move(value)) {}

    [[nodiscard]] const T& get() const { return m_value; }
    [[nodiscard]] const T& operator()() const { return m_value; }

    void set(T value) {
        if constexpr (requires(const T& a, const T& b) { a == b; }) {
            if (m_value == value) return;
        } else if constexpr (std::is_trivially_copyable_v<T>) {
            if (std::memcmp(&m_value, &value, sizeof(T)) == 0) return;
        }
        m_value = std::move(value);
        SignalHook::notify(this);
    }

    template <class F>
    void update(F&& fn) {
        T next = fn(m_value);
        set(std::move(next));
    }

    Signal& operator=(T value) {
        set(std::move(value));
        return *this;
    }

private:
    T m_value{};
};

} // namespace bamboo
