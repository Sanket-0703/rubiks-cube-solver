#include "bench_command.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "cubecore/build_info.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/search/scramble_set.hpp"
#include "cubecore/search/solver_factory.hpp"
#include "cubecore/util/statistics.hpp"

namespace {

using Cube = cubecore::RubiksCubeBitboard;

struct Contender {
    cubecore::Algorithm algorithm;
    bool multithreaded;
};

/// A sentence on the resume, as something that can be measured.
struct Claim {
    std::string_view name;
    std::size_t distance;
    double limitMs;
    std::array<Contender, 3> contenders;
};

constexpr std::array<Claim, 1> kClaims{{
    {.name = "depth8",
     .distance = 8,
     .limitMs = 3000,
     .contenders = {{{.algorithm = cubecore::Algorithm::BidirectionalBfs, .multithreaded = false},
                     {.algorithm = cubecore::Algorithm::Dfs, .multithreaded = true},
                     {.algorithm = cubecore::Algorithm::Iddfs, .multithreaded = true}}}},
}};

const Claim& findClaim(std::string_view name) {
    for (const Claim& claim : kClaims) {
        if (claim.name == name) {
            return claim;
        }
    }
    throw std::invalid_argument("unknown claim '" + std::string{name} + "'");
}

/// Solves every scramble and returns the times in milliseconds. Adds a line per solve to `csv`.
std::vector<double> timeSolver(const cubecore::Solver<Cube>& solver, unsigned threads,
                               std::size_t distance,
                               const std::vector<cubecore::SeededScramble>& scrambles,
                               std::ofstream& csv) {
    std::vector<double> times;
    for (const cubecore::SeededScramble& scramble : scrambles) {
        Cube cube;
        cube.applyMoves(scramble.moves);
        const cubecore::Solution solution = solver.solve(cube, {.maxDepth = distance});
        // The scrambles are exactly `distance` moves away, so this is what every solver owes us.
        if (!solution.solved() || solution.moves.size() != distance) {
            throw std::logic_error(std::string{solver.name()} + " failed on seed " +
                                   std::to_string(scramble.seed));
        }
        const std::chrono::duration<double, std::milli> ms = solution.elapsed;
        times.push_back(ms.count());
        if (csv.is_open()) {
            csv << solver.name() << ',' << threads << ',' << scramble.seed << ','
                << cubecore::formatMoves(scramble.moves) << ','
                << cubecore::formatMoves(solution.moves) << ',' << solution.nodes << ','
                << solution.storedPositions << ',' << ms.count() << '\n';
        }
    }
    return times;
}

}  // namespace

int runBench(const BenchOptions& options) {
    const Claim& claim = findClaim(options.claim);
    const std::size_t distance = options.distance.value_or(claim.distance);

    const cubecore::BuildInfo info = cubecore::buildInfo();
    if (!cubecore::isBenchmarkBuild(info)) {
        if (distance == claim.distance) {
            throw std::runtime_error(
                "a claim can't be judged by a build that isn't optimised. Use:\n"
                "  cmake --workflow --preset release");
        }
        std::cerr << "warning: not an optimised build, so these times mean nothing\n";
    }

    std::ofstream csv;
    if (!options.csvPath.empty()) {
        csv.open(options.csvPath);
        if (!csv) {
            throw std::runtime_error("can't write to " + options.csvPath);
        }
        csv << std::fixed << std::setprecision(3)
            << "algorithm,threads,seed,scramble,solution,nodes,stored_positions,ms\n";
    }

    std::cerr << "Finding " << options.count << " scrambles exactly " << distance
              << " moves from solved...\n";
    const auto scrambles = cubecore::scramblesAtDistance(distance, options.count);

    std::cout << "Claim \"" << claim.name << "\": every solve under " << claim.limitMs << " ms\n"
              << scrambles.size() << " scrambles, " << distance << " moves from solved, seeds "
              << scrambles.front().seed << " to " << scrambles.back().seed << "\n"
              << info.compilerId << ' ' << info.compilerVersion << ", " << info.buildType << "\n\n"
              << "algorithm  threads  median ms     p95 ms     max ms\n"
              << std::fixed << std::setprecision(1);

    bool met = true;
    for (const Contender& contender : claim.contenders) {
        const unsigned threads = contender.multithreaded ? options.threads : 1;
        const auto solver = cubecore::makeSolver<Cube>(contender.algorithm, threads);
        const std::vector<double> times = timeSolver(*solver, threads, distance, scrambles, csv);
        const double slowest = cubecore::percentile(times, 100);
        met = met && slowest < claim.limitMs;
        std::cout << std::left << std::setw(9) << solver->name() << std::right << std::setw(9)
                  << threads << std::setw(11) << cubecore::percentile(times, 50) << std::setw(11)
                  << cubecore::percentile(times, 95) << std::setw(11) << slowest << '\n'
                  << std::flush;  // one line at a time: each solver can take a minute
    }

    if (distance != claim.distance) {
        std::cout << "\nNot a test of the claim, which is about " << claim.distance << " moves.\n";
        return 0;
    }
    std::cout << "\nClaim " << (met ? "met" : "NOT met") << ".\n";
    return met ? 0 : 1;
}
