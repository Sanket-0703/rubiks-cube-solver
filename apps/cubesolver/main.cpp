#include <CLI/CLI.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "bench_command.hpp"
#include "cubecore/build_info.hpp"
#include "cubecore/model/facelets.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube_1d_array.hpp"
#include "cubecore/model/rubiks_cube_3d_array.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/notation/scramble.hpp"
#include "cubecore/render/net.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver_factory.hpp"

namespace {

void printInfo(const cubecore::BuildInfo& info) {
    std::cout << "cubesolver " << info.version << '\n'
              << "  compiler      " << info.compilerId << ' ' << info.compilerVersion << '\n'
              << "  C++ standard  " << info.cplusplus << '\n'
              << "  build type    " << info.buildType << '\n'
              << "  sanitizers    " << info.sanitizers << '\n'
              << "  coverage      " << (info.coverage ? "on" : "off") << '\n'
              << "  hw threads    " << std::thread::hardware_concurrency() << '\n'
              << "  benchmarkable " << (cubecore::isBenchmarkBuild(info) ? "yes" : "no") << '\n';
}

/// --color auto: colour only when writing to a terminal and NO_COLOR (no-color.org) isn't set.
cubecore::NetStyle chooseStyle(const std::string& color) {
    if (color == "always") {
        return cubecore::NetStyle::Ansi256;
    }
    if (color == "never") {
        return cubecore::NetStyle::Plain;
    }
    const bool noColorSet = std::getenv("NO_COLOR") != nullptr;  // NOLINT(concurrency-mt-unsafe)
    const bool terminal = isatty(STDOUT_FILENO) != 0;
    return (terminal && !noColorSet) ? cubecore::NetStyle::Ansi256 : cubecore::NetStyle::Plain;
}

/// Parses a scramble, or prints the error with a caret under the offending character.
std::optional<std::vector<cubecore::Move>> parseOrReport(const std::string& text) {
    try {
        return cubecore::parseMoves(text);
    } catch (const cubecore::NotationError& e) {
        std::cerr << "error: " << e.what() << '\n'
                  << "  " << text << '\n'
                  << "  " << std::string(e.position(), ' ') << "^\n";
        return std::nullopt;
    }
}

std::string countMoves(std::size_t n) {
    return std::to_string(n) + (n == 1 ? " move" : " moves");
}

struct ShowOptions {
    std::string scramble;
    std::string color = "auto";
    bool facelets = false;
};

int runShow(const ShowOptions& options) {
    const auto moves = parseOrReport(options.scramble);
    if (!moves) {
        return 1;
    }
    cubecore::RubiksCube3dArray cube;
    cube.applyMoves(*moves);

    std::cout << "Scramble: " << (moves->empty() ? "(none)" : cubecore::formatMoves(*moves)) << " ("
              << countMoves(moves->size()) << ")\n\n"
              << cubecore::renderNet(cube, chooseStyle(options.color)) << '\n'
              << "Solved: " << (cube.isSolved() ? "yes" : "no") << '\n';
    if (options.facelets) {
        std::cout << "Facelets: " << cubecore::toFaceletString(cube) << '\n';
    }
    return 0;
}

struct ScrambleOptions {
    std::size_t length = 20;
    std::optional<std::uint64_t> seed;
};

int runScramble(const ScrambleOptions& options) {
    std::uint64_t seed = 0;
    if (options.seed) {
        seed = *options.seed;
    } else {
        std::random_device device;
        seed = (std::uint64_t{device()} << 32U) | device();
        // stderr, so `$(cubesolver scramble)` captures only the moves.
        std::cerr << "seed " << seed << " (pass --seed " << seed << " to repeat)\n";
    }
    std::cout << cubecore::formatMoves(cubecore::randomScramble(options.length, seed)) << '\n';
    return 0;
}

/// Set by Ctrl-C, so a long search stops cleanly and still reports how far it got.
std::atomic<bool> interrupted{false};
static_assert(std::atomic<bool>::is_always_lock_free, "needed to set it from a signal handler");

extern "C" void onInterrupt(int /*signal*/) {
    interrupted.store(true, std::memory_order_relaxed);
}

/// One thread per core.
unsigned defaultThreads() {
    return std::max(1U, std::thread::hardware_concurrency());  // 0 means "unknown"
}

enum class Model : std::uint8_t { Bitboard, Array1d, Array3d };

struct SolveOptions {
    std::string scramble;
    cubecore::Algorithm algorithm = cubecore::Algorithm::Iddfs;
    Model model = Model::Bitboard;
    std::optional<std::size_t> maxDepth;
    std::optional<std::uint64_t> maxNodes;
    unsigned threads = defaultThreads();
};

/// 1234567 -> "1,234,567".
std::string withCommas(std::uint64_t n) {
    std::string text = std::to_string(n);
    for (std::size_t i = text.size(); i > 3; i -= 3) {
        text.insert(i - 3, ",");
    }
    return text;
}

template <cubecore::CubeModel Cube>
int solveWith(const std::vector<cubecore::Move>& scramble, const SolveOptions& options) {
    Cube cube;
    cube.applyMoves(scramble);
    const auto solver = cubecore::makeSolver<Cube>(options.algorithm, options.threads);

    cubecore::SearchLimits limits;
    // Undoing the scramble is always a solution, so there's never a reason to look deeper.
    limits.maxDepth = options.maxDepth.value_or(std::min(scramble.size(), cubecore::kGodsNumber));
    if (options.maxNodes) {
        limits.maxNodes = *options.maxNodes;
    }
    limits.cancel = &interrupted;
    std::signal(SIGINT, onInterrupt);  // NOLINT(cert-err33-c): without it Ctrl-C just kills us

    const cubecore::Solution solution = solver->solve(cube, limits);

    if (solution.solved()) {
        std::cout << "Solution:  "
                  << (solution.moves.empty() ? "(already solved)"
                                             : cubecore::formatMoves(solution.moves))
                  << " (" << countMoves(solution.moves.size())
                  << (solver->findsShortest() ? ", shortest possible" : ", may not be the shortest")
                  << ")\n";
    } else {
        std::cout << "Solution:  none (" << toString(solution.status) << ")\n";
    }
    std::cout << "Nodes:     " << withCommas(solution.nodes) << '\n';
    if (solution.storedPositions > 0) {
        std::cout << "Stored:    " << withCommas(solution.storedPositions) << " positions\n";
    }
    const std::chrono::duration<double, std::milli> ms = solution.elapsed;
    std::cout << "Time:      " << std::fixed << std::setprecision(ms.count() < 10 ? 3 : 1)
              << ms.count() << " ms\n";
    return solution.solved() ? 0 : 1;
}

int runSolve(const SolveOptions& options) {
    const auto moves = parseOrReport(options.scramble);
    if (!moves) {
        return 1;
    }
    std::cout << "Scramble:  " << (moves->empty() ? "(none)" : cubecore::formatMoves(*moves))
              << " (" << countMoves(moves->size()) << ")\n";
    switch (options.model) {
        case Model::Bitboard:
            return solveWith<cubecore::RubiksCubeBitboard>(*moves, options);
        case Model::Array1d:
            return solveWith<cubecore::RubiksCube1dArray>(*moves, options);
        case Model::Array3d:
            return solveWith<cubecore::RubiksCube3dArray>(*moves, options);
    }
    return 1;
}

}  // namespace

// The signature of main is fixed by the standard, so argv can't be made const.
int main(int argc, char** argv) {  // NOLINT(misc-const-correctness)
    try {
        const cubecore::BuildInfo info = cubecore::buildInfo();
        int exitCode = 0;

        CLI::App app{"Rubik's Cube solver: BFS, DFS, IDDFS and Korf's IDA* with pattern databases",
                     "cubesolver"};
        app.set_version_flag("-V,--version", std::string{info.version});
        app.require_subcommand(1);

        CLI::App* infoCmd = app.add_subcommand("info", "Show how this binary was built");
        infoCmd->callback([&info] { printInfo(info); });

        ShowOptions show;
        CLI::App* showCmd = app.add_subcommand("show", "Apply a scramble and draw the cube");
        showCmd->add_option("-s,--scramble", show.scramble, "Moves, e.g. \"R U R' U'\"");
        showCmd->add_option("--color", show.color, "Coloured output")
            ->check(CLI::IsMember({"auto", "always", "never"}))
            ->capture_default_str();
        showCmd->add_flag("--facelets", show.facelets,
                          "Also print the 54-character facelet string");
        showCmd->callback([&] { exitCode = runShow(show); });

        ScrambleOptions scramble;
        CLI::App* scrambleCmd = app.add_subcommand("scramble", "Print a random scramble");
        scrambleCmd->add_option("-n,--length", scramble.length, "Number of moves")
            ->check(CLI::Range(std::size_t{0}, std::size_t{1000}))
            ->capture_default_str();
        scrambleCmd->add_option("--seed", scramble.seed, "Seed, for a repeatable scramble");
        scrambleCmd->callback([&] { exitCode = runScramble(scramble); });

        SolveOptions solve;
        CLI::App* solveCmd = app.add_subcommand("solve", "Solve a scrambled cube");
        solveCmd->add_option("-s,--scramble", solve.scramble, "Moves, e.g. \"R U R' U'\"")
            ->required();
        const std::map<std::string, cubecore::Algorithm> algorithms{
            {"bfs", cubecore::Algorithm::Bfs},
            {"bidir", cubecore::Algorithm::BidirectionalBfs},
            {"dfs", cubecore::Algorithm::Dfs},
            {"iddfs", cubecore::Algorithm::Iddfs}};
        solveCmd->add_option("-a,--algo", solve.algorithm, "Search algorithm (default iddfs)")
            ->transform(CLI::CheckedTransformer(algorithms))
            ->option_text("bfs|bidir|dfs|iddfs");
        const std::map<std::string, Model> models{
            {"bitboard", Model::Bitboard}, {"1d", Model::Array1d}, {"3d", Model::Array3d}};
        solveCmd->add_option("--model", solve.model, "Cube model (default bitboard)")
            ->transform(CLI::CheckedTransformer(models))
            ->option_text("bitboard|1d|3d");
        solveCmd
            ->add_option("--max-depth", solve.maxDepth,
                         "Longest solution to look for (default: the scramble's length)")
            ->check(CLI::Range(std::size_t{0}, cubecore::kGodsNumber))
            ->option_text("0-20");
        solveCmd->add_option("--max-nodes", solve.maxNodes, "Give up after this many nodes");
        solveCmd->add_option("--threads", solve.threads, "For dfs and iddfs (default: all cores)")
            ->check(CLI::Range(1U, 256U))
            ->option_text("N");
        solveCmd->callback([&] { exitCode = runSolve(solve); });

        BenchOptions bench;
        bench.threads = defaultThreads();
        CLI::App* benchCmd = app.add_subcommand("bench", "Measure a speed claim on many scrambles");
        benchCmd->add_option("--claim", bench.claim, "Which claim to measure")
            ->required()
            ->check(CLI::IsMember({"depth8"}))
            ->option_text("depth8");
        benchCmd->add_option("--count", bench.count, "How many scrambles")
            ->check(CLI::Range(std::size_t{1}, std::size_t{10000}))
            ->option_text("N (default 100)");
        benchCmd->add_option("--distance", bench.distance, "Try shorter scrambles, as a quick test")
            ->check(CLI::Range(std::size_t{1}, std::size_t{10}))
            ->option_text("1-10");
        benchCmd->add_option("--threads", bench.threads, "For dfs and iddfs (default: all cores)")
            ->check(CLI::Range(1U, 256U))
            ->option_text("N");
        benchCmd->add_option("--csv", bench.csvPath, "Also write every solve to this file");
        benchCmd->callback([&] { exitCode = runBench(bench); });

        CLI11_PARSE(app, argc, argv);
        return exitCode;
    } catch (const std::exception& e) {
        // Anything a subcommand throws ends here: print it and exit non-zero, never terminate().
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
