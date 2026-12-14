#pragma once

#include <stdint.h>

enum {
    ROUND_RECOVERY_TIMEOUT_MS = 18000,
    ROUND_RECOVERY_REPLAN_MS = 45000,
    ROUND_RECOVERY_MAX_GAP_MS = 300,
    ROUND_RECOVERY_HORIZONTAL_TOLERANCE = 44,
    ROUND_RECOVERY_VERTICAL_TOLERANCE = 36
};

typedef struct {
    uint32_t epoch, ms, timer;
    int x, y, z, eligible, defer;
} RoundRecoverySample;

typedef struct {
    uint32_t epoch, timer, stationary_ms, active_ms, replans;
    int x, y, z, tracking, triggered;
} RoundRecoveryState;

static inline void round_recovery_reset(RoundRecoveryState *state)
{
    *state = (RoundRecoveryState){0};
}

/* The caller binds the state to one walker and supplies gameplay eligibility.
 * The native timer must keep counting down while the walker remains stationary.
 * An anchor catches slow travel that consecutive coordinate deltas would miss. */
static inline int round_recovery_update(RoundRecoveryState *state,
                                        RoundRecoverySample sample)
{
    if (state->triggered) return 0;
    if (!sample.eligible || !sample.ms || !sample.timer) {
        state->tracking = 0;
        state->stationary_ms = state->active_ms = state->replans = 0;
        return 0;
    }

    int64_t dx = (int64_t)sample.x - state->x;
    int64_t dy = (int64_t)sample.y - state->y;
    int64_t dz = (int64_t)sample.z - state->z;
    if (!state->tracking || sample.epoch - state->epoch != 1u ||
        sample.ms > ROUND_RECOVERY_MAX_GAP_MS || sample.timer == state->timer ||
        dx < -ROUND_RECOVERY_HORIZONTAL_TOLERANCE ||
        dx > ROUND_RECOVERY_HORIZONTAL_TOLERANCE ||
        dy < -ROUND_RECOVERY_VERTICAL_TOLERANCE ||
        dy > ROUND_RECOVERY_VERTICAL_TOLERANCE ||
        dz < -ROUND_RECOVERY_HORIZONTAL_TOLERANCE ||
        dz > ROUND_RECOVERY_HORIZONTAL_TOLERANCE) {
        state->x = sample.x;
        state->y = sample.y;
        state->z = sample.z;
        state->stationary_ms = state->active_ms = state->replans = 0;
    } else if (sample.timer > state->timer) {
        /* Native replans can repeatedly restart the countdown. Keep the
         * original position anchor, but credit no time for the reset. */
        ++state->replans;
        state->stationary_ms = 0;
    } else {
        state->active_ms += sample.ms;
        state->stationary_ms += sample.ms;
    }

    state->tracking = 1;
    state->epoch = sample.epoch;
    state->timer = sample.timer;
    state->triggered = !sample.defer && state->stationary_ms &&
        (state->stationary_ms >= ROUND_RECOVERY_TIMEOUT_MS ||
         (state->replans >= 2 && state->active_ms >= ROUND_RECOVERY_REPLAN_MS));
    return state->triggered;
}
