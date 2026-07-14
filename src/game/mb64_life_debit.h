#ifndef MB64_LIFE_DEBIT_H
#define MB64_LIFE_DEBIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MB64_LIFE_DEBIT_LOCAL_PLAYER = 0 };

typedef struct {
    bool pending;
    uint16_t playerIndex;
} Mb64DeathLifeDebit;

static inline void mb64_death_life_debit_reset(Mb64DeathLifeDebit *state) {
    if (state == NULL) {
        return;
    }
    state->pending = false;
    state->playerIndex = MB64_LIFE_DEBIT_LOCAL_PLAYER;
}

static inline bool mb64_death_life_debit_begin(Mb64DeathLifeDebit *state,
                                                bool mb64Active,
                                                uint16_t playerIndex,
                                                int8_t *numLives) {
    if (state == NULL || numLives == NULL ||
        playerIndex != MB64_LIFE_DEBIT_LOCAL_PLAYER) {
        return false;
    }

    /* An accepted local death starts a new transaction. Inactive and
     * zero-life deaths cannot create an early-debit receipt. */
    mb64_death_life_debit_reset(state);
    if (!mb64Active || *numLives <= 0) {
        return false;
    }

    (*numLives)--;
    state->pending = true;
    state->playerIndex = playerIndex;
    return true;
}

static inline bool mb64_death_life_debit_should_apply_exit(
        Mb64DeathLifeDebit *state, uint16_t playerIndex) {
    if (state == NULL || !state->pending || state->playerIndex != playerIndex) {
        return true;
    }

    state->pending = false;
    return false;
}

#endif
