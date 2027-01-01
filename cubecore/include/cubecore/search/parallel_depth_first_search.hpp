#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/search/depth_first_search.hpp"
#include "cubecore/search/move_pruning.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// DepthFirstSearch on several threads, with the same answer as on one.
///
/// The search splits into one task for each way to make the first three moves (3,240 of them, in
/// the order a single thread would try them). Threads take the next task as soon as they're free,
/// so fast and slow cores all stay busy.
///
/// When a task finds a solution, later tasks are dropped but earlier ones are finished, because
/// one of those may hold the solution a single thread would have found first. That makes the
/// result repeatable. Only the node count varies from run to run.
template <CubeModel Cube>
class ParallelDepthFirstSearch {
public:
    /// Searches this shallow take a few milliseconds; starting threads isn't worth it.
    static constexpr std::size_t kSerialDepth = 5;

    /// Searches of up to `serialDepth` moves run on the calling thread alone. Tests lower it to
    /// run the threaded code on small searches.
    ParallelDepthFirstSearch(SearchBudget& budget, unsigned threads,
                             std::size_t serialDepth = kSerialDepth) noexcept
        : budget_(&budget), threads_(threads), serialDepth_(std::max(serialDepth, kSplitDepth)) {}

    /// Looks for the solved cube at most `maxDepth` moves from `start`.
    [[nodiscard]] SolveStatus run(const Cube& start, std::size_t maxDepth) {
        path_.clear();
        if (threads_ <= 1 || maxDepth <= serialDepth_) {
            DepthFirstSearch<Cube> dfs{*budget_};
            const SolveStatus status = dfs.run(start, maxDepth);
            path_ = dfs.path();
            return status;
        }

        const std::optional<std::vector<Task>> tasks = split(start);
        if (!tasks) {
            return budget_->stopReason();
        }
        Shared shared{*budget_};
        {
            std::vector<std::jthread> workers;
            workers.reserve(threads_);
            for (unsigned i = 0; i < threads_; ++i) {
                workers.emplace_back([&] { work(*tasks, maxDepth, shared); });
            }
        }  // every jthread is joined here, so nothing below is shared any more

        budget_->charge(shared.nodes);
        if (shared.bestTask != kNone) {
            path_ = std::move(shared.bestPath);
            return SolveStatus::Solved;
        }
        return shared.stopReason;
    }

    /// The solution, after run() has returned Solved.
    [[nodiscard]] const std::vector<Move>& path() const noexcept { return path_; }

private:
    static constexpr std::size_t kSplitDepth = 3;
    static constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

    /// The first moves of a search, and the position they lead to.
    struct Task {
        Cube cube;
        std::vector<Move> moves;
    };

    /// Everything the threads share.
    struct Shared {
        explicit Shared(const SearchBudget& budget) noexcept
            : maxNodes(budget.remaining()), cancel(budget.cancelFlag()) {}

        std::uint64_t maxNodes;
        const std::atomic<bool>* cancel;

        std::atomic<std::size_t> nextTask{0};
        std::atomic<std::uint64_t> nodes{0};
        std::atomic<SolveStatus> stopReason{SolveStatus::NotFound};

        /// The earliest task with a solution so far. Written with the mutex held, read without.
        std::atomic<std::size_t> bestTask{kNone};
        std::mutex mutex;
        std::vector<Move> bestPath;
    };

    /// One thread's SearchBudget. It claims nodes from the shared count a block at a time, so the
    /// threads only touch shared memory once every few thousand nodes.
    class WorkerBudget {
    public:
        explicit WorkerBudget(Shared& shared) noexcept : shared_(&shared) {}
        WorkerBudget(const WorkerBudget&) = delete;
        WorkerBudget(WorkerBudget&&) = delete;
        WorkerBudget& operator=(const WorkerBudget&) = delete;
        WorkerBudget& operator=(WorkerBudget&&) = delete;
        /// Gives back what was claimed but not used, so the total is exact.
        ~WorkerBudget() { shared_->nodes -= unused_; }

        void startTask(std::size_t task) noexcept { task_ = task; }

        [[nodiscard]] bool spend() noexcept {
            if (unused_ == 0 && !claimBlock()) {
                return false;
            }
            --unused_;
            return true;
        }

        [[nodiscard]] SolveStatus stopReason() const noexcept { return stopReason_; }

    private:
        static constexpr std::uint64_t kBlock = 4096;

        [[nodiscard]] bool claimBlock() noexcept {
            if (shared_->bestTask.load(std::memory_order_relaxed) < task_) {
                stopReason_ = SolveStatus::Cancelled;  // an earlier task has the answer
                return false;
            }
            if (shared_->cancel != nullptr && shared_->cancel->load(std::memory_order_relaxed)) {
                stopReason_ = SolveStatus::Cancelled;
                shared_->stopReason = SolveStatus::Cancelled;
                return false;
            }
            std::uint64_t claimed = shared_->nodes.load(std::memory_order_relaxed);
            std::uint64_t block = std::min(kBlock, shared_->maxNodes - claimed);
            // If another thread gets in first, the exchange fails and reloads `claimed`.
            while (block > 0 && !shared_->nodes.compare_exchange_weak(claimed, claimed + block,
                                                                      std::memory_order_relaxed)) {
                block = std::min(kBlock, shared_->maxNodes - claimed);
            }
            if (block == 0) {
                stopReason_ = SolveStatus::NodeLimit;
                shared_->stopReason = SolveStatus::NodeLimit;
                return false;
            }
            unused_ = block;
            return true;
        }

        Shared* shared_;
        std::size_t task_ = 0;
        std::uint64_t unused_ = 0;
        SolveStatus stopReason_ = SolveStatus::NotFound;
    };

    /// The tasks, in the order a single thread would reach them; nothing if the budget ran out. A
    /// position that's already solved isn't split further, so its task finds it at once.
    [[nodiscard]] std::optional<std::vector<Task>> split(const Cube& start) {
        std::vector<Task> tasks{{.cube = start, .moves = {}}};
        for (std::size_t depth = 0; depth < kSplitDepth; ++depth) {
            std::vector<Task> next;
            for (Task& task : tasks) {
                if (task.cube.isSolved()) {
                    next.push_back(std::move(task));
                    continue;
                }
                for (const Move move : movesAfter(lastFace(task))) {
                    if (!budget_->spend()) {
                        return std::nullopt;
                    }
                    Task child = task;
                    child.cube.apply(move);
                    child.moves.push_back(move);
                    next.push_back(std::move(child));
                }
            }
            tasks = std::move(next);
        }
        return tasks;
    }

    [[nodiscard]] static std::optional<Face> lastFace(const Task& task) {
        if (task.moves.empty()) {
            return std::nullopt;
        }
        return face(task.moves.back());
    }

    /// What each thread runs: take a task, search it, repeat.
    static void work(const std::vector<Task>& tasks, std::size_t maxDepth, Shared& shared) {
        WorkerBudget budget{shared};
        DepthFirstSearch<Cube, WorkerBudget> dfs{budget};
        while (true) {
            const std::size_t i = shared.nextTask.fetch_add(1, std::memory_order_relaxed);
            if (i >= tasks.size()) {
                return;
            }
            const Task& task = tasks[i];
            budget.startTask(i);
            const SolveStatus status =
                dfs.run(task.cube, maxDepth - task.moves.size(), lastFace(task));
            if (status == SolveStatus::NotFound) {
                continue;
            }
            if (status == SolveStatus::Solved) {
                const std::scoped_lock lock{shared.mutex};
                if (i < shared.bestTask) {
                    shared.bestTask = i;
                    shared.bestPath = task.moves;
                    shared.bestPath.insert(shared.bestPath.end(), dfs.path().begin(),
                                           dfs.path().end());
                }
            }
            return;  // solved, or stopped: any task this thread took next would come later still
        }
    }

    SearchBudget* budget_;
    unsigned threads_;
    std::size_t serialDepth_;
    std::vector<Move> path_;
};

}  // namespace cubecore
