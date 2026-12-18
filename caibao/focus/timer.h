#pragma once

#include <cstdint>

namespace caibao {

struct FocusPlan {
    int minutes = 25;
    int rounds = 4;
    int short_break = 5;
    int long_break = 15;

    bool Valid() const {
        return minutes >= 1 && minutes <= 90 && rounds >= 1 && rounds <= 12 && short_break >= 1 &&
               short_break <= 30 && long_break >= 1 && long_break <= 60;
    }
};

// All times come from the caller's monotonic clock, in milliseconds.
// Only the owner thread may mutate a session.
class FocusTimer {
public:
    enum class Phase { Idle, Work, ShortBreak, LongBreak, Done };
    Phase phase() const { return phase_; }
    bool active() const { return phase_ != Phase::Idle && phase_ != Phase::Done; }
    bool paused() const { return paused_; }
    int completed() const { return completed_; }
    const FocusPlan& plan() const { return plan_; }
    int Duration() const {
        const int minutes = phase_ == Phase::ShortBreak  ? plan_.short_break
                            : phase_ == Phase::LongBreak ? plan_.long_break
                                                         : plan_.minutes;
        return minutes * 60000;
    }
    int Remaining(int64_t now) const {
        if (phase_ == Phase::Idle)
            return Duration();
        if (phase_ == Phase::Done)
            return 0;
        if (paused_)
            return frozen_;
        return deadline_ > now ? static_cast<int>(deadline_ - now) : 0;
    }
    bool Start(int64_t now, FocusPlan plan = {}) {
        if (active() || !plan.Valid())
            return false;
        plan_ = plan;
        completed_ = 0;
        phase_ = Phase::Work;
        deadline_ = now + Duration();
        return true;
    }
    // Advance from the previous deadline so a late callback never extends the plan.
    bool Update(int64_t now) {
        bool changed = false;
        while (active() && !paused_ && now >= deadline_) {
            changed = true;
            if (phase_ == Phase::Work) {
                ++completed_;
                if (completed_ == plan_.rounds) {
                    phase_ = Phase::Done;
                    break;
                }
                phase_ = completed_ % 4 == 0 ? Phase::LongBreak : Phase::ShortBreak;
            } else {
                phase_ = Phase::Work;
            }
            deadline_ += Duration();
        }
        return changed;
    }
    bool Pause(int64_t now) {
        Update(now);
        if (!active() || paused_)
            return false;
        frozen_ = Remaining(now);
        paused_ = true;
        return true;
    }
    bool Resume(int64_t now) {
        if (!paused_)
            return false;
        deadline_ = now + frozen_;
        paused_ = false;
        return true;
    }
    void Stop() { *this = FocusTimer{}; }

private:
    FocusPlan plan_;
    Phase phase_ = Phase::Idle;
    int64_t deadline_ = 0;
    int frozen_ = 0;
    int completed_ = 0;
    bool paused_ = false;
};

}  // namespace caibao
