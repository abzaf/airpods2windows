#pragma once

#include <chrono>
#include <optional>

namespace airpods {
enum class EarAction { none, pause, resume };

class EarCountCheck {
public:
    EarAction accept(int count) {
        if (count < 0) {
            pending_.reset();
            return EarAction::none;
        }
        if (!stable_ || count == stable_) {
            stable_ = count;
            pending_.reset();
            return EarAction::none;
        }
        if (count != pending_) {
            pending_ = count;
            return EarAction::none;
        }
        const int previous = *stable_;
        stable_ = count;
        pending_.reset();
        if (previous == 2 && count < 2) return EarAction::pause;
        if (count == 2) return EarAction::resume;
        return EarAction::none;
    }

private:
    std::optional<int> stable_;
    std::optional<int> pending_;
};

enum class MediaStatus { playing, paused, other };

class PauseOwnership {
public:
    void invalidate() {
        changed_ = true;
        pausedAt_.reset();
    }

    void observe(MediaStatus next) {
        if (status_ == next) return;
        status_ = next;
        if (expectingPause_ && next == MediaStatus::paused) {
            expectingPause_ = false;
            return;
        }
        invalidate();
    }

    void pauseAccepted(std::chrono::steady_clock::time_point now) {
        if (!changed_) pausedAt_ = now;
    }

    bool activeAt(std::chrono::steady_clock::time_point now) {
        if (!pausedAt_) return false;
        if (now - *pausedAt_ <= std::chrono::seconds(60)) return true;
        pausedAt_.reset();
        return false;
    }

private:
    std::optional<std::chrono::steady_clock::time_point> pausedAt_;
    MediaStatus status_ = MediaStatus::playing;
    bool expectingPause_ = true;
    bool changed_ = false;
};
} // namespace airpods
