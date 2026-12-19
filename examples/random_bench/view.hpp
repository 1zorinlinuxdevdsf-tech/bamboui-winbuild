#pragma once
#include <bamboo/bamboo.hpp>
#include <chrono>

namespace random_bench_example {

void mark_start(std::chrono::steady_clock::time_point start);
bamboo::Element build(bamboo::Ui& ui);

} // namespace random_bench_example
