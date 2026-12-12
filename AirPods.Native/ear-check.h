#pragma once
#include "pods-report.h"
#include <utility>

namespace airpods {

enum class EarStep : int32_t { idle, bothIn, leftOut, leftBack, matched, failed };

// The address and its BLE address type travel together throughout the check.
template<typename Advertiser>
class EarCheck {
public:
    void start(Clock::time_point now) {
        using namespace std::chrono_literals;
        eligible_.clear();
        observed_.clear();
        advanceAt_.reset();
        deadline_ = now + 60s;
        step_ = EarStep::bothIn;
    }

    EarStep step() const { return step_; }

    void observe(Advertiser sender, const PodsReport& report, Clock::time_point now) {
        using namespace std::chrono_literals;
        if (step_ < EarStep::bothIn || step_ > EarStep::leftBack || now >= deadline_ ||
            report.model != 0x2027 || report.charging[0] || report.charging[1]) return;
        if (step_ != EarStep::bothIn && !eligible_.contains(sender)) return;
        if (!report.inEar[1] || report.inEar[0] != (step_ != EarStep::leftOut)) return;

        observed_.insert(sender);
        if (!advanceAt_) advanceAt_ = now + 2s;
    }

    std::optional<Advertiser> advance(Clock::time_point now) {
        if (step_ < EarStep::bothIn || step_ > EarStep::leftBack) return std::nullopt;
        if (now >= deadline_) {
            step_ = EarStep::failed;
            return std::nullopt;
        }
        if (!advanceAt_ || now < *advanceAt_) return std::nullopt;
        eligible_ = std::exchange(observed_, {});
        advanceAt_.reset();
        if (step_ == EarStep::bothIn) step_ = EarStep::leftOut;
        else if (step_ == EarStep::leftOut) step_ = EarStep::leftBack;
        else {
            step_ = eligible_.size() == 1 ? EarStep::matched : EarStep::failed;
            if (step_ == EarStep::matched) return *eligible_.begin();
        }
        return std::nullopt;
    }

private:
    EarStep step_ = EarStep::idle;
    std::set<Advertiser> eligible_;
    std::set<Advertiser> observed_;
    std::optional<Clock::time_point> advanceAt_;
    Clock::time_point deadline_{};
};
} // namespace airpods
