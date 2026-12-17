#pragma once

#include "midi/jobs.hpp"

#include <cstdint>
#include <thread>

namespace d50::midi {

using JobId = std::uint64_t;

struct JobUpdate {
    JobId id{};
    std::optional<protocol::Progress> progress;  // latest only
    std::vector<std::string> log;
    std::optional<JobResult> result;  // the last update of a job
};

// Runs one job at a time on its own thread. All methods belong to one owner thread.
// The controller stays busy until poll() has handed out the result, so a new job can
// never be confused with the results of an old one.
class JobController {
public:
    explicit JobController(std::shared_ptr<const TransportFactory> factory,
                           std::shared_ptr<Clock> clock = std::make_shared<SystemClock>());
    // Cancels and waits for a running job; ports are closed afterwards.
    ~JobController();
    JobController(const JobController&) = delete;
    JobController& operator=(const JobController&) = delete;

    [[nodiscard]] std::vector<Backend> backends() const { return factory_->backends(); }
    [[nodiscard]] bool busy() const noexcept { return current_ != nullptr; }
    [[nodiscard]] Result<JobId> start(JobRequest request);
    void cancel();
    [[nodiscard]] JobUpdate poll();

private:
    struct Job {
        JobId id{};
        std::shared_ptr<Mailbox> mailbox;
        std::mutex mutex;
        JobUpdate pending;
        std::thread worker;
    };

    std::shared_ptr<const TransportFactory> factory_;
    std::shared_ptr<Clock> clock_;
    std::unique_ptr<Job> current_;
    JobId last_id_{};
};

}  // namespace d50::midi
