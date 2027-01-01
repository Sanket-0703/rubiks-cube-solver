#pragma once

#include <chrono>
#include <concepts>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

#include "cubecore/model/rubiks_cube.hpp"
#include "cubecore/search/search_types.hpp"

namespace cubecore {

/// What a solver needs from a cube model: the RubiksCube operations, copying, comparing and
/// hashing. The model must be `final`, so the compiler knows exactly which apply() a search calls
/// and never goes through the vtable.
template <typename Cube>
concept CubeModel = std::derived_from<Cube, RubiksCube> && std::is_final_v<Cube> &&
                    std::regular<Cube> && requires(const Cube& cube) {
                        { std::hash<Cube>{}(cube) } -> std::convertible_to<std::size_t>;
                    };

/// A search algorithm that solves one cube model. Solvers are picked at run time through this
/// interface, and each one is a template over the model, so the search loop itself makes no
/// virtual calls.
template <CubeModel Cube>
class Solver {
public:
    virtual ~Solver() = default;

    /// Short name, e.g. "bfs".
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    /// True if a solution is always as short as possible.
    [[nodiscard]] virtual bool findsShortest() const noexcept = 0;

    /// Searches for moves that solve `cube`, and times it. Before a solution is returned it's
    /// replayed on the cube; a solver that got it wrong throws std::logic_error instead.
    [[nodiscard]] Solution solve(const Cube& cube, const SearchLimits& limits = {}) const {
        const auto start = std::chrono::steady_clock::now();
        SearchBudget budget{limits};
        Solution solution = search(cube, limits, budget);
        solution.nodes = budget.nodes();
        solution.elapsed = std::chrono::steady_clock::now() - start;

        if (solution.solved()) {
            Cube check = cube;
            check.applyMoves(solution.moves);
            if (!check.isSolved()) {
                throw std::logic_error(std::string{name()} +
                                       " returned moves that don't solve the cube");
            }
        }
        return solution;
    }

protected:
    Solver() = default;
    Solver(const Solver&) = default;
    Solver(Solver&&) = default;
    Solver& operator=(const Solver&) = default;
    Solver& operator=(Solver&&) = default;

private:
    /// The algorithm. Fills in status, moves and storedPositions; solve() does the rest.
    [[nodiscard]] virtual Solution search(const Cube& start, const SearchLimits& limits,
                                          SearchBudget& budget) const = 0;
};

}  // namespace cubecore
