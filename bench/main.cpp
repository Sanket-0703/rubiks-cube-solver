// Google Benchmark's usual main(), plus one thing: every report says how cubecore was built, and
// a build whose numbers mean nothing (debug, sanitizers, coverage) says so loudly.

#include <benchmark/benchmark.h>
#include <iostream>
#include <string>

#include "cubecore/build_info.hpp"

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }

    const cubecore::BuildInfo info = cubecore::buildInfo();
    benchmark::AddCustomContext(
        "cubecore", std::string{info.version} + ", " + std::string{info.buildType} + ", " +
                        std::string{info.compilerId} + " " + std::string{info.compilerVersion});
    if (!cubecore::isBenchmarkBuild(info)) {
        std::cerr << "warning: not an optimised build; don't quote these numbers. Use:\n"
                     "  cmake --workflow --preset release\n";
    }

    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
