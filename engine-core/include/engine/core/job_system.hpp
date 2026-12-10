#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core {

class JobSystem {
public:
    using Job = std::function<void()>;

    explicit JobSystem(std::size_t worker_count = 0) {
        if (worker_count == 0) {
            const auto hardware = static_cast<std::size_t>(std::thread::hardware_concurrency());
            worker_count = hardware > 1 ? hardware - 1 : 1;
        }
        workers_.reserve(worker_count);
        for (std::size_t i = 0; i < worker_count; ++i) {
            workers_.emplace_back([this] { worker_loop(); });
        }
    }

    ~JobSystem() {
        {
            std::lock_guard lock(mutex_);
            stop_ = true;
        }
        cv_.notify_all();
        for (auto& thread : workers_) {
            if (thread.joinable()) thread.join();
        }
    }

    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;

    // Returns false for an empty job, a stopped pool, or queue allocation failure.
    [[nodiscard]] bool submit(Job job) {
        if (!job) return false;
        try {
            {
                std::lock_guard lock(mutex_);
                if (stop_) return false;
                queue_.push(std::move(job));
            }
        } catch (...) {
            return false;
        }
        cv_.notify_one();
        return true;
    }

    // Executes [begin, end). All task state is heap-owned by the queued jobs,
    // so no worker can outlive the state used by the calling stack frame.
    template <typename Fn>
    void parallel_for(std::int64_t begin, std::int64_t end, Fn&& fn,
                      std::int64_t grain = 1) {
        if (end <= begin) return;
        if (grain < 1) grain = 1;

        const auto distance = static_cast<std::uint64_t>(end) -
                              static_cast<std::uint64_t>(begin);
        if (workers_.empty() || distance <= static_cast<std::uint64_t>(grain)) {
            for (auto index = begin; index < end; ++index) fn(index);
            return;
        }

        struct SharedState {
            explicit SharedState(std::int64_t first, std::int64_t last)
                : next(first), end(last) {}
            std::atomic<std::int64_t> next;
            const std::int64_t end;
            std::atomic<std::size_t> pending{1}; // caller thread
            std::mutex failure_mutex;
            std::exception_ptr failure;
        };

        using Function = std::decay_t<Fn>;
        auto state = std::make_shared<SharedState>(begin, end);
        auto function = std::make_shared<Function>(std::forward<Fn>(fn));

        const auto task = [state, function]() noexcept {
            while (true) {
                auto index = state->next.load(std::memory_order_relaxed);
                while (index < state->end &&
                       !state->next.compare_exchange_weak(
                           index, index + 1, std::memory_order_relaxed,
                           std::memory_order_relaxed)) {
                }
                if (index >= state->end) break;

                try {
                    (*function)(index);
                } catch (...) {
                    std::lock_guard lock(state->failure_mutex);
                    if (!state->failure) state->failure = std::current_exception();
                }
            }

            if (state->pending.fetch_sub(1, std::memory_order_acq_rel) == 1) {
                state->pending.notify_all();
            }
        };

        // Count each task before publishing it. If enqueue fails, undo the
        // count; the caller still processes the entire remaining range.
        for (std::size_t i = 0; i < workers_.size(); ++i) {
            state->pending.fetch_add(1, std::memory_order_relaxed);
            if (!submit(task)) {
                state->pending.fetch_sub(1, std::memory_order_relaxed);
                break;
            }
        }

        task();
        auto pending = state->pending.load(std::memory_order_acquire);
        while (pending != 0) {
            state->pending.wait(pending, std::memory_order_acquire);
            pending = state->pending.load(std::memory_order_acquire);
        }

        std::exception_ptr failure;
        {
            std::lock_guard lock(state->failure_mutex);
            failure = state->failure;
        }
        if (failure) std::rethrow_exception(failure);
    }

    void submit_main(Job job) {
        if (!job) return;
        std::lock_guard lock(main_mutex_);
        main_queue_.push(std::move(job));
    }

    void drain_main() {
        std::queue<Job> local;
        {
            std::lock_guard lock(main_mutex_);
            std::swap(local, main_queue_);
        }
        while (!local.empty()) {
            local.front()();
            local.pop();
        }
    }

    [[nodiscard]] std::size_t worker_count() const noexcept { return workers_.size(); }

private:
    void worker_loop() {
        while (true) {
            Job job;
            {
                std::unique_lock lock(mutex_);
                cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
                if (stop_ && queue_.empty()) return;
                job = std::move(queue_.front());
                queue_.pop();
            }
            job();
        }
    }

    std::vector<std::thread> workers_;
    std::queue<Job> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;

    std::queue<Job> main_queue_;
    std::mutex main_mutex_;
};

} // namespace engine::core
