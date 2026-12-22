#pragma once

#include "GameDataManager.h"

#include <algorithm>
#include <cmath>
#include <vector>

struct CalibCandidate {
    uintptr_t dp = 0;
    double lastX = 0;
    double scoreMs = 0;
    int samples = 0;
    int matchedLeftMs = 0;
    int matchedRightMs = 0;
    long long lastSeenMs = 0;
    bool wasAttacking = false;
    long long creditedKeyRiseMs = 0;
    int attackMatches = 0;
};

class LocalCalibrator {
public:
    uintptr_t localDp = 0;

    void reset() {
        localDp = 0;
        missingFrames_ = 0;
        heldSign_ = 0;
        heldSinceMs_ = 0;
        lastStepMs_ = 0;
        attackKeyWasDown_ = false;
        lastKeyRiseMs_ = 0;
        candidates_.clear();
    }

    void step(const std::vector<Actor>& actors, long long nowMs, int heldSign) {
        if (heldSign != heldSign_) {
            heldSign_ = heldSign;
            heldSinceMs_ = nowMs;
        }

        const int dtMs = lastStepMs_ == 0 ? 0 : static_cast<int>(std::clamp(nowMs - lastStepMs_, 0LL, 50LL));
        lastStepMs_ = nowMs;

        for (const Actor& actor : actors) {
            CalibCandidate* found = nullptr;
            for (auto& candidate : candidates_) {
                if (candidate.dp == actor.dp) {
                    found = &candidate;
                    break;
                }
            }
            if (!found) {
                candidates_.push_back({actor.dp, actor.pos_x, 0, 0, 0, 0, nowMs});
                continue;
            }
            const double dx = actor.pos_x - found->lastX;
            found->lastX = actor.pos_x;
            found->lastSeenMs = nowMs;
            const bool inputStable = heldSign != 0 && nowMs - heldSinceMs_ >= 80;
            if (inputStable && dtMs > 0 && std::abs(dx) > 0.25) {
                const double dxSign = dx > 0 ? 1.0 : -1.0;
                const bool matched = dxSign == heldSign;
                found->scoreMs += matched ? dtMs : -dtMs;
                found->samples++;
                if (matched && heldSign < 0) found->matchedLeftMs += dtMs;
                if (matched && heldSign > 0) found->matchedRightMs += dtMs;
            }
        }

        candidates_.erase(std::remove_if(candidates_.begin(), candidates_.end(), [nowMs](const CalibCandidate& c) {
            return nowMs - c.lastSeenMs > 800;
        }), candidates_.end());

        CalibCandidate* best = nullptr;
        double secondScore = -1e9;
        for (auto& candidate : candidates_) {
            if (!best || candidate.scoreMs > best->scoreMs) {
                if (best) secondScore = best->scoreMs;
                best = &candidate;
            } else if (candidate.scoreMs > secondScore) {
                secondScore = candidate.scoreMs;
            }
        }
        if (best && best->scoreMs >= 180 &&
            best->matchedLeftMs >= 60 &&
            best->matchedRightMs >= 60 &&
            best->samples >= 20 &&
            best->scoreMs - secondScore >= 80) {
            localDp = best->dp;
            candidates_.clear();
        }
    }

    // Second identification signal: your own attack key press is followed within 250 ms by exactly one fighter
    // starting an attack. Two matches for one fighter and none for the others identifies you. Call after step().
    void stepAttack(const std::vector<Actor>& actors, long long nowMs, bool attackKeyDown) {
        if (localDp != 0) return;
        const bool keyRise = attackKeyDown && !attackKeyWasDown_;
        attackKeyWasDown_ = attackKeyDown;
        if (keyRise) lastKeyRiseMs_ = nowMs;

        for (const Actor& actor : actors) {
            CalibCandidate* candidate = nullptr;
            for (auto& c : candidates_) {
                if (c.dp == actor.dp) {
                    candidate = &c;
                    break;
                }
            }
            if (!candidate) continue;
            const bool rise = actor.is_attacking && !candidate->wasAttacking;
            candidate->wasAttacking = actor.is_attacking;
            if (rise && lastKeyRiseMs_ != 0 && nowMs - lastKeyRiseMs_ <= 250 &&
                candidate->creditedKeyRiseMs != lastKeyRiseMs_) {
                candidate->creditedKeyRiseMs = lastKeyRiseMs_;
                ++candidate->attackMatches;
            }
        }

        CalibCandidate* best = nullptr;
        int second = 0;
        for (auto& candidate : candidates_) {
            if (!best || candidate.attackMatches > best->attackMatches) {
                if (best) second = std::max(second, best->attackMatches);
                best = &candidate;
            } else {
                second = std::max(second, candidate.attackMatches);
            }
        }
        if (best && best->attackMatches >= 2 && second == 0) {
            localDp = best->dp;
            candidates_.clear();
        }
    }

    std::string status() const {
        if (localDp) return "Calibrated local actor";
        return "Move left/right or attack once to identify your fighter (" + std::to_string(candidates_.size()) + " candidates)";
    }

private:
    int missingFrames_ = 0;
    int heldSign_ = 0;
    long long heldSinceMs_ = 0;
    long long lastStepMs_ = 0;
    bool attackKeyWasDown_ = false;
    long long lastKeyRiseMs_ = 0;
    std::vector<CalibCandidate> candidates_;
};
