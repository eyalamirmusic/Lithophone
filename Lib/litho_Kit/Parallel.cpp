#include "Parallel.h"

#include <eacp/Core/Threads/ThreadPool.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>

namespace Litho::Kit
{
namespace
{
// The caller claims ranges too and waits only for claimed ones, so a busy or
// stopped pool costs speed, never progress.
struct Job
{
    void work()
    {
        while (true)
        {
            auto begin = next.fetch_add(step);

            if (begin >= count)
                return;

            auto end = std::min(begin + step, count);
            (*body)(begin, end);

            if (finished.fetch_add(end - begin) + end - begin == count)
            {
                auto lock = std::lock_guard(mutex);
                done.notify_all();
            }
        }
    }

    void wait()
    {
        auto lock = std::unique_lock(mutex);
        done.wait(lock, [this] { return finished.load() == count; });
    }

    const std::function<void(int, int)>* body = nullptr;
    int count = 0;
    int step = 1;
    std::atomic<int> next {0};
    std::atomic<int> finished {0};
    std::mutex mutex;
    std::condition_variable done;
};
} // namespace

void parallelRanges(int count,
                    const std::function<void(int, int)>& body,
                    int minimumRange)
{
    if (count <= 0)
        return;

    // None at all where the platform has no threads, as in a browser's page.
    auto threads = std::max(eacp::Threads::ThreadPool::defaultThreadCount(), 1);
    auto step = std::max({count / (threads * 4), minimumRange, 1});

    if (threads == 1 || step >= count)
    {
        body(0, count);
        return;
    }

    auto job = std::make_shared<Job>();
    job->body = &body;
    job->count = count;
    job->step = step;

    auto helpers = std::min(threads, (count + step - 1) / step) - 1;

    for (auto i = 0; i < helpers; ++i)
        eacp::Threads::ThreadPool::shared().submit([job] { job->work(); });

    job->work();
    job->wait();
}
} // namespace Litho::Kit
