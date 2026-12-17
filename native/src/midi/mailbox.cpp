#include "midi/mailbox.hpp"

#include <utility>

namespace d50::midi {

void Mailbox::post(const taureon::midi::MidiStreamEvent& event) {
    const auto at = clock_->now();
    {
        const std::scoped_lock lock(mutex_);
        if (received_.size() >= capacity) overflowed_ = true;
        else received_.push_back({event, at});
    }
    changed_.notify_one();
}

void Mailbox::request_cancel() {
    {
        const std::scoped_lock lock(mutex_);
        cancelled_ = true;
        if (on_cancel_) on_cancel_();
    }
    changed_.notify_one();
}

bool Mailbox::cancelled() const {
    const std::scoped_lock lock(mutex_);
    return cancelled_;
}

bool Mailbox::overflowed() const {
    const std::scoped_lock lock(mutex_);
    return overflowed_;
}

std::vector<Mailbox::Received> Mailbox::wait(const TimePoint until) {
    std::unique_lock lock(mutex_);
    clock_->wait_until(lock, changed_, until, [this] { return cancelled_ || overflowed_ || !received_.empty(); });
    return std::exchange(received_, {});
}

Mailbox::CancelGuard::CancelGuard(Mailbox& mailbox, std::function<void()> action) : mailbox_(mailbox) {
    const std::scoped_lock lock(mailbox_.mutex_);
    if (mailbox_.cancelled_) action();
    mailbox_.on_cancel_ = std::move(action);
}

Mailbox::CancelGuard::~CancelGuard() {
    const std::scoped_lock lock(mailbox_.mutex_);
    mailbox_.on_cancel_ = nullptr;
}

}  // namespace d50::midi
