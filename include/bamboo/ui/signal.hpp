#pragma once
#include <functional>
#include <utility>

namespace bamboo {

// Minimal reactive cell. Reading never allocates; writing bumps a value and
// asks the host to schedule a repaint. Fine-grained dependency tracking
// (Computed<T> / Effect) lands with the retained diff pass.
class SignalHook {
public:
    static void install(std::function<void()> fn);
    static void notify();
};

template <class T>
class Signal {
public:
    Signal() = default;
    Signal(T value) : m_value(std::move(value)) {}

    [[nodiscard]] const T& get() const { return m_value; }
    [[nodiscard]] const T& operator()() const { return m_value; }

    void set(T value) {
        if (m_value == value) return;
        m_value = std::move(value);
        SignalHook::notify();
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
