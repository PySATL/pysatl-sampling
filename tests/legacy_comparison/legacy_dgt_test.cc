#include <array>
#include <expected>
#include <span>
#include <vector>

#include "tests/legacy_test_support.h"
#include "gtest/gtest.h"

namespace test::legacy_comparison {
namespace {
TEST(Toolchain, Cxx23ExpectedAndSpan) {
    const std::array input{0.125, 0.25};
    std::expected<std::span<const double>, int> values{input};
    EXPECT_EQ(values.transform([](auto span) { return span.size(); }).value(), input.size());
}

struct LegacyDgtCase {
    const char *name;
    std::vector<double> uniforms;
    std::vector<int> expected;
};

using LegacyDgtTest = ::testing::TestWithParam<LegacyDgtCase>;

TEST_P(LegacyDgtTest, ReturnsExpectedSamples) {
    const auto &test_case = GetParam();
    ASSERT_FALSE(test_case.uniforms.empty());
    ASSERT_EQ(test_case.uniforms.size(), test_case.expected.size());

    legacy::Stream stream(test_case.uniforms);
    legacy::Oracle oracle(stream);
    ASSERT_EQ(stream.draws(), 0u);

    for (std::size_t i = 0; i < test_case.expected.size(); ++i) {
        SCOPED_TRACE(::testing::Message() << "draw " << i << ", u=" << test_case.uniforms[i]);
        EXPECT_EQ(oracle.next(), test_case.expected[i]);
        EXPECT_EQ(stream.draws(), i + 1);
    }
}

// DGT weights {1, 0, 3} produce CDF values {0.25, 0.25, 1}.
INSTANTIATE_TEST_SUITE_P(
    KnownResults, LegacyDgtTest,
    ::testing::Values(LegacyDgtCase{"BelowBoundary", {0.125}, {0}},
                      LegacyDgtCase{"AtBoundary", {0.25}, {0}},
                      LegacyDgtCase{"AboveZeroMass", {0.375}, {2}},
                      LegacyDgtCase{"MultipleDraws", {0.125, 0.25, 0.375, 0.875}, {0, 0, 2, 2}}),
    [](const ::testing::TestParamInfo<LegacyDgtCase> &info) { return info.param.name; });
} // namespace
} // namespace test::legacy_comparison
