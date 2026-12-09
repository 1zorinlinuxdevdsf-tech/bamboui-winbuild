#include <bamboo/core/hot.hpp>

#include <bamboo_abi_hash.hpp>

namespace bamboo::hot {

const Config* config() {
#if defined(__GNUC__) || defined(__clang__)
    // Weak reference: null when the app was not built through BambooHot.cmake.
    return bamboo_hot_config ? bamboo_hot_config() : nullptr;
#else
    return nullptr;
#endif
}

const char* abi_hash() { return BAMBOO_ABI_HASH; }

} // namespace bamboo::hot
