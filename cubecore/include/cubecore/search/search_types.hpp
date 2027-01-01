#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

#include "cubecore/model/move.hpp"

namespace cubecore {

/// Every position can be solved in at most 20 face turns ("God's number", proved in 2010).
inline constexpr std::size_t kGodsNumber = 20;

/// When to give up. The defaults never stop a depth-first search early.
struct SearchLimits {
    /// Longest solution to look for.
    std::size_t maxDepth = kGodsNumber;

    /// Most nodes (positions made by turning a face) to visit. Exact on one thread; with several,
    /// a search can stop a few thousand nodes early.
    std::uint64_t maxNodes = std::numeric_limits<std::uint64_t>::max();

    /// Most positions a search may keep in memory. Only the two BFS solvers store positions. The
    /// default is enough for everything up to 6 moves from the start (8.2 million positions);
    /// distance 7 has another 101 million.
    std::size_t maxStoredPositions = 10'000'000;

    /// Set to true from another thread or a signal handler to stop the search. May be null.
    const std::atomic<bool>* cancel = nullptr;
};

enum class SolveStatus : std::uint8_t {
    Solved,
    NotFound,     ///< The whole search finished: there is no solution within maxDepth moves.
    NodeLimit,    ///< Stopped at maxNodes.
    MemoryLimit,  ///< Stopped at maxStoredPositions.
    Cancelled,    ///< Stopped through SearchLimits::cancel.
};

/// A sentence fragment for messages, e.g. "no solution within the depth limit".
[[nodiscard]] std::string_view toString(SolveStatus status) noexcept;

struct Solution {
    SolveStatus status = SolveStatus::NotFound;
    /// Empty unless status is Solved. (The {} lets solvers write {.status = ...} and leave this
    /// out without a missing-initializer warning.)
    std::vector<Move> moves{};            // NOLINT(readability-redundant-member-init)
    std::uint64_t nodes = 0;              ///< Positions made by turning a face, repeats included.
    std::size_t storedPositions = 0;      ///< Positions held in memory at the end (BFS solvers).
    std::chrono::nanoseconds elapsed{0};  ///< Wall-clock time.

    [[nodiscard]] bool solved() const noexcept { return status == SolveStatus::Solved; }
};

/// Counts nodes and says when a search has to stop. Solvers call spend() once per node.
class SearchBudget {
public:
    explicit SearchBudget(const SearchLimits& limits) noexcept
        : maxNodes_(limits.maxNodes), cancel_(limits.cancel) {}

    /// Accounts for one more node. False means stop now and return stopReason().
    [[nodiscard]] bool spend() noexcept {
        if (nodes_ == maxNodes_) {
            stopReason_ = SolveStatus::NodeLimit;
            return false;
        }
        // Reading the shared flag at every node would slow the search down, so look now and then.
        if (nodes_ % kCancelCheckInterval == 0 && cancel_ != nullptr &&
            cancel_->load(std::memory_order_relaxed)) {
            stopReason_ = SolveStatus::Cancelled;
            return false;
        }
        ++nodes_;
        return true;
    }

    /// Accounts for nodes that were counted elsewhere, by the threads of a parallel search.
    void charge(std::uint64_t nodes) noexcept { nodes_ += nodes; }

    [[nodiscard]] std::uint64_t nodes() const noexcept { return nodes_; }
    [[nodiscard]] std::uint64_t remaining() const noexcept { return maxNodes_ - nodes_; }
    [[nodiscard]] const std::atomic<bool>* cancelFlag() const noexcept { return cancel_; }
    [[nodiscard]] SolveStatus stopReason() const noexcept { return stopReason_; }

private:
    static constexpr std::uint64_t kCancelCheckInterval = 4096;

    std::uint64_t maxNodes_;
    const std::atomic<bool>* cancel_;
    std::uint64_t nodes_ = 0;
    SolveStatus stopReason_ = SolveStatus::NotFound;
};

}  // namespace cubecore
