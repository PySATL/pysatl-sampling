#include <array>

#include "benchmark/benchmark.h"
#include "tests/legacy_test_support.h"

namespace test::benchmarks {
namespace {
constexpr std::array uniforms{0.125, 0.25, 0.375, 0.875};

void LegacyDgt(benchmark::State &state) {
    legacy::Stream stream(uniforms);
    legacy::Oracle oracle(stream);
    for ([[maybe_unused]] auto iteration : state)
        benchmark::DoNotOptimize(oracle.next());
}
void ReferenceInverse(benchmark::State &state) {
    legacy::Stream stream(uniforms);
    for ([[maybe_unused]] auto iteration : state)
        benchmark::DoNotOptimize(stream.next() <= 0.25 ? 0 : 2);
}
BENCHMARK(LegacyDgt);
BENCHMARK(ReferenceInverse);
} // namespace
} // namespace test::benchmarks
