#pragma once

#include <coroutine>
#include <exception>
#include <utility>

namespace demoscene {

class retrace_runner;

/**
 * @brief A part of a program written as it ran from start to end: a coroutine that waits for
 *        the vertical retraces where the original waited for them, run a retrace at a time by
 *        a retrace_runner.
 *
 * A task starts when it is awaited (or, for a program's own, when the runner starts it), runs
 * to the retrace it waits for -- `co_await runner.vertical_retrace()` -- and goes on from there
 * at the next; one awaiting another goes on when that one ends, in the same retrace. What a task
 * throws comes out where it is awaited, and out of the runner for a program's own.
 *
 * Move-only: it owns its coroutine.
 */
class [[nodiscard]] retrace_task {
public:
    struct promise_type {
        std::coroutine_handle <> continuation;      // the task awaiting this one, if any
        std::exception_ptr exception;

        retrace_task get_return_object() noexcept {
            return retrace_task(std::coroutine_handle <promise_type>::from_promise(*this));
        }
        std::suspend_always initial_suspend() noexcept { return {}; }
        auto final_suspend() noexcept {
            struct to_continuation {
                bool await_ready() noexcept { return false; }
                std::coroutine_handle <> await_suspend(std::coroutine_handle <promise_type> h) noexcept {
                    const std::coroutine_handle <> next = h.promise().continuation;
                    return next ? next : std::noop_coroutine();
                }
                void await_resume() noexcept {}
            };
            return to_continuation{};
        }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { exception = std::current_exception(); }
    };

    retrace_task(retrace_task&& other) noexcept : m_handle(std::exchange(other.m_handle, {})) {}
    retrace_task& operator=(retrace_task&& other) noexcept {
        if (this != &other) {
            destroy();
            m_handle = std::exchange(other.m_handle, {});
        }
        return *this;
    }
    retrace_task(const retrace_task&) = delete;
    retrace_task& operator=(const retrace_task&) = delete;
    ~retrace_task() { destroy(); }

    /// Starts the task; the awaiting one goes on when it ends, with what it threw thrown.
    auto operator co_await() noexcept {
        struct awaiter {
            std::coroutine_handle <promise_type> task;
            bool await_ready() noexcept { return false; }
            std::coroutine_handle <> await_suspend(std::coroutine_handle <> awaiting) noexcept {
                task.promise().continuation = awaiting;
                return task;
            }
            void await_resume() {
                if (task.promise().exception) {
                    std::rethrow_exception(task.promise().exception);
                }
            }
        };
        return awaiter{m_handle};
    }

private:
    friend class retrace_runner;

    retrace_task() noexcept = default;
    explicit retrace_task(std::coroutine_handle <promise_type> h) noexcept : m_handle(h) {}

    void destroy() noexcept {
        if (m_handle) {
            m_handle.destroy();
        }
    }

    std::coroutine_handle <promise_type> m_handle{};
};

/**
 * @brief Runs a program's retrace_task a retrace at a time: each run_retrace() goes on from the
 *        retrace it waits for to the next, or to its end.
 */
class retrace_runner {
public:
    /// The wait for the next vertical retrace, for a task to await.
    [[nodiscard]] auto vertical_retrace() noexcept {
        struct awaiter {
            retrace_runner& runner;
            bool await_ready() noexcept { return false; }
            void await_suspend(std::coroutine_handle <> waiting) noexcept { runner.m_waiting = waiting; }
            void await_resume() noexcept {}
        };
        return awaiter{*this};
    }

    /// Makes @p program the one run, from its start.
    void start(retrace_task program) noexcept {
        m_program = std::move(program);
        m_waiting = m_program.m_handle;
    }

    /// Runs the program from where it waits to the next retrace it waits for, or to its end.
    /// @returns whether it waits for a retrace: false once it has ended, or with none started.
    /// Rethrows what the program threw.
    bool run_retrace() {
        if (!m_waiting) {
            return false;
        }
        const std::coroutine_handle <> waiting = std::exchange(m_waiting, {});
        waiting.resume();
        if (m_program.m_handle.done() && m_program.m_handle.promise().exception) {
            std::rethrow_exception(std::exchange(m_program.m_handle.promise().exception, {}));
        }
        return static_cast <bool>(m_waiting);
    }

private:
    retrace_task m_program;
    std::coroutine_handle <> m_waiting;
};

} // namespace demoscene
