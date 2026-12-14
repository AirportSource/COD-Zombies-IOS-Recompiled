#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "round_recovery.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static RoundRecoverySample initial_sample(void)
{
    return (RoundRecoverySample){
        .epoch = 1, .ms = 100, .timer = 100000,
        .x = -128, .y = 256, .z = 1024, .eligible = 1,
    };
}

static int advance(RoundRecoveryState *state, RoundRecoverySample *sample, uint32_t elapsed)
{
    ++sample->epoch;
    sample->ms = elapsed;
    --sample->timer;
    return round_recovery_update(state, *sample);
}

static void no_recovery_for(RoundRecoveryState *state, RoundRecoverySample *sample,
                            uint32_t elapsed)
{
    while (elapsed > 100) {
        CHECK(!advance(state, sample, 100));
        elapsed -= 100;
    }
    if (elapsed)
        CHECK(!advance(state, sample, elapsed));
}

static void timeout_and_latch(void)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();

    CHECK(!round_recovery_update(&state, sample));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS - 1);
    CHECK(advance(&state, &sample, 1));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS);

    sample.eligible = 0;
    CHECK(!advance(&state, &sample, 100));
    sample.eligible = 1;
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS + 100);

    round_recovery_reset(&state);
    CHECK(!advance(&state, &sample, 100));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS - 100);
    CHECK(advance(&state, &sample, 100));
}

static void allowed_motion(void)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();

    CHECK(!round_recovery_update(&state, sample));
    sample.x += 44;
    sample.y -= 36;
    sample.z += 44;
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS / 2);
    sample.x -= 88;
    sample.y += 72;
    sample.z -= 88;
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS / 2 - 100);
    CHECK(advance(&state, &sample, 100));
}

static void cumulative_motion(void)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();

    CHECK(!round_recovery_update(&state, sample));
    for (unsigned step = 0; step < 3 * ROUND_RECOVERY_TIMEOUT_MS / 100; ++step) {
        ++sample.z;
        CHECK(!advance(&state, &sample, 100));
    }
}

enum Interruption {
    INELIGIBLE,
    MISSING_EPOCH,
    DUPLICATE_EPOCH,
    CLOCK_GAP,
    ZERO_TIME,
    UNCHANGED_TIMER,
    INCREASED_TIMER,
    EXPIRED_TIMER,
    X_MOVEMENT,
    Y_MOVEMENT,
    Z_MOVEMENT,
    FAR_MOVEMENT,
};

static void interrupts_proof(enum Interruption cause)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();
    uint32_t elapsed = 100;

    if (cause == FAR_MOVEMENT)
        sample.x = INT_MIN;
    CHECK(!round_recovery_update(&state, sample));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS - 100);

    switch (cause) {
    case INELIGIBLE:      sample.eligible = 0; break;
    case MISSING_EPOCH:   ++sample.epoch; break;
    case DUPLICATE_EPOCH: --sample.epoch; break;
    case CLOCK_GAP:      elapsed = ROUND_RECOVERY_MAX_GAP_MS + 1; break;
    case ZERO_TIME:      elapsed = 0; break;
    case UNCHANGED_TIMER: ++sample.timer; break;
    case INCREASED_TIMER: sample.timer += 2; break;
    case EXPIRED_TIMER:   sample.timer = 1; break;
    case X_MOVEMENT:      sample.x += 45; break;
    case Y_MOVEMENT:      sample.y -= 37; break;
    case Z_MOVEMENT:      sample.z -= 45; break;
    case FAR_MOVEMENT:    sample.x = INT_MAX; break;
    }
    CHECK(!advance(&state, &sample, elapsed));
    sample.eligible = 1;
    if (cause == EXPIRED_TIMER)
        sample.timer = 100000;
    if (cause == INELIGIBLE || cause == ZERO_TIME || cause == EXPIRED_TIMER)
        CHECK(!advance(&state, &sample, 100));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS - 1);
    CHECK(advance(&state, &sample, 1));
}

static void max_interval_and_epoch_wrap(void)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();

    sample.epoch = UINT32_MAX;
    CHECK(!round_recovery_update(&state, sample));
    CHECK(!advance(&state, &sample, ROUND_RECOVERY_MAX_GAP_MS));
    CHECK(sample.epoch == 0);
    no_recovery_for(&state, &sample,
                    ROUND_RECOVERY_TIMEOUT_MS - ROUND_RECOVERY_MAX_GAP_MS - 100);
    CHECK(advance(&state, &sample, 100));
}

static void deferred_expiry(void)
{
    RoundRecoveryState state = {0};
    RoundRecoverySample sample = initial_sample();
    sample.defer = 1;
    CHECK(!round_recovery_update(&state, sample));
    no_recovery_for(&state, &sample, ROUND_RECOVERY_TIMEOUT_MS + 100);
    CHECK(!state.triggered);
    sample.defer = 0;
    CHECK(advance(&state, &sample, 100));
    CHECK(!advance(&state, &sample, 100));
}

int main(void)
{
    deferred_expiry();
    timeout_and_latch();
    allowed_motion();
    cumulative_motion();
    for (enum Interruption cause = INELIGIBLE; cause <= FAR_MOVEMENT; ++cause)
        interrupts_proof(cause);
    max_interval_and_epoch_wrap();
    puts("PASS round recovery timing, movement, interruptions, rollover, and latch");
    return 0;
}
