#ifndef MB64_BTCM_INTEGRATION_H
#define MB64_BTCM_INTEGRATION_H

#include "types.h"
#include "mb64.h"
#include <mb64_btcm.h>

struct MarioState;
struct Object;

struct Mb64BtcmE2eProbe {
    u8 passed;
    u8 icon_count;
    u8 health_segments;
    u8 mana_segments;
    u16 defense_health;
    u8 defense_mana;
    u8 defense_hurt_counter;
    u8 authored_badges;
    u8 fins_early_acceleration;
    u8 fins_late_acceleration;
    u16 fins_strength;
    u16 fins_flutter_speed;
    u8 squish_hurt_delta;
    u8 magnet_enabled;
    u8 magnet_mana_unchanged;
};
void mb64_btcm_begin_level(const mb64_level_t *level, struct MarioState *m);
void mb64_btcm_end_level(void);
int mb64_btcm_is_active(void);
u32 mb64_btcm_equipped_badges(void);
int mb64_btcm_has_badge(u8 badgeId);
void mb64_btcm_equip_badge(u8 badgeId);
u8 mb64_btcm_mana(void);
u8 mb64_btcm_max_mana(void);
u16 mb64_btcm_max_health(void);
int mb64_btcm_handle_hurt_tick(struct MarioState *m);
void mb64_btcm_update(struct MarioState *m);
int mb64_btcm_apply_coin(struct MarioState *m, struct Object *coin);
int mb64_btcm_apply_breaststroke(struct MarioState *m, s16 *swimStrength);
void mb64_btcm_apply_fins_strength(struct MarioState *m, s16 *swimStrength);
int mb64_btcm_apply_flutter_kick(struct MarioState *m, s16 *swimStrength);
u8 mb64_btcm_mario_squish_hurt_delta(struct MarioState *m);
void mb64_btcm_update_coin_magnet(struct Object *coin);
void mb64_btcm_render_hud(void);
struct Mb64BtcmE2eProbe mb64_btcm_run_e2e_probe(struct MarioState *m, int fullHud);

#endif
