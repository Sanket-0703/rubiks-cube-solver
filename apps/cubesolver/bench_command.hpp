#pragma once

#include <cstddef>
#include <optional>
#include <string>

struct BenchOptions {
    std::string claim;
    std::size_t count = 100;
    std::optional<std::size_t> distance;
    unsigned threads = 1;
    std::string csvPath;
};

/// `cubesolver bench`: times each solver a claim names on the same seeded scrambles. Returns 0 if
/// even the slowest solve was fast enough, and 1 if not.
int runBench(const BenchOptions& options);
