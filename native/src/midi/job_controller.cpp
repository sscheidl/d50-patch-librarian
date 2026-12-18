#include "midi/job_controller.hpp"

#include <exception>
#include <utility>

namespace d50::midi {

JobController::JobController(std::shared_ptr<const TransportFactory> factory, std::shared_ptr<Clock> clock)
    : factory_(std::move(factory)), clock_(std::move(clock)) {}

JobController::~JobController() {
    if (!current_) return;
    current_->mailbox->request_cancel();
    current_->worker.join();
}

Result<JobId> JobController::start(JobRequest request) {
    if (busy()) return Error{ErrorCode::busy, "Es läuft bereits ein MIDI-Vorgang"};
    current_ = std::make_unique<Job>();
    auto& job = *current_;
    job.id = ++last_id_;
    job.pending.id = job.id;
    job.mailbox = std::make_shared<Mailbox>(clock_);
    // The job outlives its thread: poll() and the destructor join before releasing it.
    job.worker = std::thread([&job, factory = factory_, request = std::move(request)] {
        const JobObserver observer{
            [&job](const protocol::Progress& progress) {
                const std::scoped_lock lock(job.mutex);
                job.pending.progress = progress;
            },
            [&job](std::string line) {
                const std::scoped_lock lock(job.mutex);
                job.pending.log.push_back(std::move(line));
            },
        };
        JobResult result;
        try {
            result = run_job(request, *factory, job.mailbox, observer);
        } catch (const std::exception& error) {
            // Thread boundary: report instead of terminating the application. Local
            // objects have already closed the ports.
            result.error = Error{ErrorCode::transport_error, std::string("Unerwarteter Fehler: ") + error.what()};
        }
        const std::scoped_lock lock(job.mutex);
        job.pending.result = std::move(result);
    });
    return job.id;
}

void JobController::cancel() {
    if (current_) current_->mailbox->request_cancel();
}

JobUpdate JobController::poll() {
    if (!current_) return {};
    JobUpdate update{.id = current_->id};
    {
        const std::scoped_lock lock(current_->mutex);
        std::swap(update, current_->pending);
        current_->pending.id = current_->id;
    }
    if (update.result) {
        current_->worker.join();
        current_.reset();
    }
    return update;
}

}  // namespace d50::midi
