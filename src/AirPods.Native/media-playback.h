#pragma once

#include "device-identity.h"
#include "ear-playback.h"

#include <winrt/Windows.Media.Control.h>
#include <cstdint>
#include <memory>
#include <mutex>

namespace airpods {
bool hasActivePlayback(uint64_t address, Clock::time_point deadline);

class MediaPlayback {
    using Session = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession;
    using Manager = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager;
    using Status = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus;

public:
    void clear() {
        playbackChanged_.revoke();
        sessionChanged_.revoke();
        watch_.reset();
        session_ = nullptr;
        manager_ = nullptr;
    }

    void pause() {
        using namespace std::chrono_literals;
        if (ownsPause()) return;
        clear();
        const auto deadline = Clock::now() + 1s;
        manager_ = awaitResult(Manager::RequestAsync(), deadline);
        if (!manager_) return;
        session_ = manager_.GetCurrentSession();
        if (!session_) return;
        auto info = session_.GetPlaybackInfo();
        if (!info || info.PlaybackStatus() != Status::Playing ||
            !info.Controls() || !info.Controls().IsPauseEnabled()) return;

        watch_ = std::make_shared<Watch>();
        playbackChanged_ = session_.PlaybackInfoChanged(winrt::auto_revoke,
            [watch = watch_](const Session& sender, const auto&) {
                try {
                    const auto playback = sender.GetPlaybackInfo();
                    const std::lock_guard lock(watch->mutex);
                    if (playback) watch->ownership.observe(status(playback.PlaybackStatus()));
                    else watch->ownership.invalidate();
                } catch (const winrt::hresult_error&) {
                    const std::lock_guard lock(watch->mutex);
                    watch->ownership.invalidate();
                }
            });
        sessionChanged_ = manager_.CurrentSessionChanged(winrt::auto_revoke,
            [watch = watch_, original = session_](const Manager& sender, const auto&) {
                try {
                    if (sender.GetCurrentSession() == original) return;
                } catch (const winrt::hresult_error&) {
                }
                const std::lock_guard lock(watch->mutex);
                watch->ownership.invalidate();
            });

        if (Clock::now() >= deadline || manager_.GetCurrentSession() != session_) return;
        info = session_.GetPlaybackInfo();
        if (!info || info.PlaybackStatus() != Status::Playing) return;
        if (!awaitResult(session_.TryPauseAsync(), deadline)) return;
        const std::lock_guard lock(watch_->mutex);
        watch_->ownership.pauseAccepted(Clock::now());
    }

    void resume() {
        using namespace std::chrono_literals;
        if (!ownsPause() || manager_.GetCurrentSession() != session_) {
            clear();
            return;
        }
        const auto info = session_.GetPlaybackInfo();
        bool canPlay = false;
        if (info) {
            const std::lock_guard lock(watch_->mutex);
            watch_->ownership.observe(status(info.PlaybackStatus()));
            canPlay = watch_->ownership.activeAt(Clock::now()) && info.PlaybackStatus() == Status::Paused;
            watch_->ownership.invalidate();
        }
        const auto session = session_;
        clear();
        if (canPlay && info.Controls() && info.Controls().IsPlayEnabled())
            awaitResult(session.TryPlayAsync(), Clock::now() + 1s);
    }

    bool ownsPause() {
        if (!watch_) return false;
        const std::lock_guard lock(watch_->mutex);
        return watch_->ownership.activeAt(Clock::now());
    }

private:
    static MediaStatus status(Status raw) {
        if (raw == Status::Playing) return MediaStatus::playing;
        if (raw == Status::Paused) return MediaStatus::paused;
        return MediaStatus::other;
    }

    struct Watch {
        std::mutex mutex;
        PauseOwnership ownership;
    };

    std::shared_ptr<Watch> watch_;
    Manager manager_{nullptr};
    Session session_{nullptr};
    Session::PlaybackInfoChanged_revoker playbackChanged_;
    Manager::CurrentSessionChanged_revoker sessionChanged_;
};
} // namespace airpods
