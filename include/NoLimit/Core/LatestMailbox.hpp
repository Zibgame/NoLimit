#pragma once
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stop_token>
#include <utility>

namespace nolimit {
// One producer, one consumer. Swapping recycles storage; backlog is bounded to one.
// The mutex also establishes visibility of the complete payload.
template<class T> class LatestMailbox final {
public:
    void publish(T& value) {
        { std::scoped_lock lock(mutex_); if (ready_) ++dropped_; using std::swap; swap(slot_, value); ready_ = true; }
        available_.notify_one();
    }
    bool consume(T& value, std::stop_token stop) {
        std::unique_lock lock(mutex_);
        if (!available_.wait(lock, stop, [this] { return ready_; })) return false;
        using std::swap; swap(slot_, value); ready_ = false; return true;
    }
    bool try_consume(T& value) {
        std::scoped_lock lock(mutex_);
        if (!ready_) return false;
        using std::swap; swap(slot_, value); ready_ = false; return true;
    }
    [[nodiscard]] std::uint64_t dropped() const {
        std::scoped_lock lock(mutex_); return dropped_;
    }
private:
    mutable std::mutex mutex_;
    std::condition_variable_any available_;
    T slot_{};
    bool ready_{};
    std::uint64_t dropped_{};
};
}
