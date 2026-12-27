#include "ear-playback.h"
#include <cstdio>

int main() {
    using namespace airpods;
    using namespace std::chrono_literals;

    EarCountCheck count;
    if (count.accept(2) != EarAction::none || count.accept(1) != EarAction::none ||
        count.accept(2) != EarAction::none || count.accept(1) != EarAction::none ||
        count.accept(1) != EarAction::pause || count.accept(1) != EarAction::none) {
        std::fputs("A single drop paused or a confirmed drop failed to pause once.\n", stderr);
        return 1;
    }
    if (count.accept(0) != EarAction::none || count.accept(0) != EarAction::none ||
        count.accept(2) != EarAction::none || count.accept(-1) != EarAction::none ||
        count.accept(2) != EarAction::none || count.accept(2) != EarAction::resume) {
        std::fputs("The pending return survived a missing reading or did not confirm twice.\n", stderr);
        return 2;
    }
    if (count.accept(1) != EarAction::none || count.accept(-1) != EarAction::none ||
        count.accept(1) != EarAction::none || count.accept(1) != EarAction::pause) {
        std::fputs("The pending removal survived a missing reading.\n", stderr);
        return 3;
    }

    const auto now = std::chrono::steady_clock::now();
    PauseOwnership pause;
    if (pause.activeAt(now)) return 4;
    pause.pauseAccepted(now);
    pause.observe(MediaStatus::paused);
    if (!pause.activeAt(now + 60s) || pause.activeAt(now + 60s + 1ms)) {
        std::fputs("Resume is not limited to 60 seconds after the probe pauses.\n", stderr);
        return 5;
    }

    PauseOwnership manual;
    manual.observe(MediaStatus::paused);
    manual.pauseAccepted(now);
    manual.observe(MediaStatus::paused);
    if (!manual.activeAt(now + 1s)) return 6;
    manual.observe(MediaStatus::playing);
    manual.observe(MediaStatus::paused);
    if (manual.activeAt(now + 2s)) {
        std::fputs("Manual playback did not revoke automatic resume.\n", stderr);
        return 7;
    }
}
