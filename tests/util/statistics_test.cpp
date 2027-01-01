#include "cubecore/util/statistics.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <vector>

namespace {

using cubecore::percentile;

TEST(Percentile, PicksRealMeasurements) {
    const std::vector<double> values{15, 20, 35, 40, 50};
    EXPECT_EQ(percentile(values, 5), 15);
    EXPECT_EQ(percentile(values, 30), 20);
    EXPECT_EQ(percentile(values, 50), 35);
    EXPECT_EQ(percentile(values, 95), 50);
    EXPECT_EQ(percentile(values, 100), 50);
}

TEST(Percentile, SortsFirst) {
    EXPECT_EQ(percentile({9, 1, 5}, 50), 5);
}

TEST(Percentile, NinetyFifthOfAHundredIsTheNinetyFifth) {
    std::vector<double> values;
    for (int i = 100; i >= 1; --i) {
        values.push_back(i);
    }
    EXPECT_EQ(percentile(values, 95), 95);
}

TEST(Percentile, RejectsNonsense) {
    EXPECT_THROW(static_cast<void>(percentile({}, 50)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(percentile({1}, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(percentile({1}, 101)), std::invalid_argument);
}

}  // namespace
