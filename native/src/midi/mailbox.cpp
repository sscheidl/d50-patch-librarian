#include "midi/mailbox.hpp"

#include <utility>

namespace d50::midi {

void Mailbox::post(const taureon::midi::MidiStreamEvent& event) {
    const auto* lost = std::get_if<taureon::midi::MidiDataLossEvent>(&event.payload);
    {
        const std::scoped_lock lock(mutex_);
        const auto arrival = next_arrival_++;
        if (lost != nullptr && lost->affects_sysex && !loss_) loss_ = lost->reason;
        if (received_.size() < capacity) received_.push_back({event, arrival, clock_->now()});
        else if (!loss_) loss_ = taureon::midi::MidiDataLossReason::queue_overflow;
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

std::optional<taureon::midi::MidiDataLossReason> Mailbox::loss() const {
    const std::scoped_lock lock(mutex_);
    return loss_;
}

std::uint64_t Mailbox::next_arrival() const {
    const std::scoped_lock lock(mutex_);
    return next_arrival_;
}

void Mailbox::wait(const TimePoint until) {
    std::unique_lock lock(mutex_);
    clock_->wait_until(lock, changed_, until, [this] { return cancelled_ || loss_ || !received_.empty(); });
}

std::vector<Mailbox::Received> Mailbox::take() {
    const std::scoped_lock lock(mutex_);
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
