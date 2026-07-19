#include "sm64.h"
#include "types.h"
#include "gfx_dimensions.h"
#include "game_init.h"
#include "hud.h"
#include "segment2.h"
#include "level_update.h"
#include "mario.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "actors/mb64_badge/geo_header.h"

#include "mb64.h"
#include <mb64_btcm.h>
#include "mb64_btcm_integration.h"
#include "mb64_object_fields.h"
#include "mb64_object_types.h"

struct Mb64BtcmRuntime {
    bool active;
    u8 mana;
    u16 regenTimer;
    u16 witherTimer;
    u8 greedCoinCounter;
    u32 equippedBadges;
};

static struct Mb64BtcmRuntime sMb64Btcm = { 0 };

ALIGNED8 static const Texture sMb64BtcmEmptySegment[] = {
#include "textures/mb64_btcm/custom_Empty.rgba16.inc.c"
};

ALIGNED8 static const Texture sMb64BtcmManaSegment[] = {
#include "textures/mb64_btcm/custom_BP.rgba16.inc.c"
};

ALIGNED8 static const Texture sMb64BtcmHealthSegment[] = {
#include "textures/mb64_btcm/custom_HP.rgba16.inc.c"
};

void mb64_btcm_begin_level(const mb64_level_t *level, struct MarioState *m) {
    sMb64Btcm = (struct Mb64BtcmRuntime) { 0 };
    if (level == NULL || level->header.game != MB64_GAME_BTCM) {
        return;
    }

    const mb64_btcm_config_t *config = mb64_btcm_config();
    sMb64Btcm.active = true;
    sMb64Btcm.mana = config->max_mana;
    if (m != NULL) {
        m->health = config->initial_health;
        m->healCounter = 0;
        m->hurtCounter = 0;
    }
}

void mb64_btcm_end_level(void) {
    sMb64Btcm = (struct Mb64BtcmRuntime) { 0 };
}

int mb64_btcm_is_active(void) {
    return sMb64Btcm.active;
}

u32 mb64_btcm_equipped_badges(void) {
    return sMb64Btcm.equippedBadges;
}

int mb64_btcm_has_badge(u8 badgeId) {
    return badgeId < MB64_BTCM_BADGE_COUNT &&
        mb64_btcm_badge_is_equipped(sMb64Btcm.equippedBadges, (mb64_btcm_badge_t)badgeId);
}

void mb64_btcm_equip_badge(u8 badgeId) {
    if (sMb64Btcm.active && badgeId < MB64_BTCM_BADGE_COUNT) {
        sMb64Btcm.equippedBadges |= 1u << badgeId;
    }
}

u8 mb64_btcm_mana(void) {
    return sMb64Btcm.mana;
}

u8 mb64_btcm_max_mana(void) {
    return mb64_btcm_config()->max_mana;
}

u16 mb64_btcm_max_health(void) {
    return mb64_btcm_config()->initial_health;
}

int mb64_btcm_handle_hurt_tick(struct MarioState *m) {
    if (!sMb64Btcm.active || m == NULL || m != &gMarioStates[0] || m->hurtCounter == 0) {
        return FALSE;
    }

    mb64_btcm_hurt_result_t result = mb64_btcm_apply_hurt_tick(
        (u16)m->health, sMb64Btcm.mana, (u8)m->hurtCounter, sMb64Btcm.equippedBadges);
    m->health = result.health;
    m->hurtCounter = result.hurt_counter;
    sMb64Btcm.mana = result.mana;
    return TRUE;
}

void mb64_btcm_update(struct MarioState *m) {
    if (!sMb64Btcm.active || m == NULL || m != &gMarioStates[0]) {
        return;
    }

    const mb64_btcm_config_t *config = mb64_btcm_config();
    if (mb64_btcm_has_badge(MB64_BTCM_BADGE_WITHER)) {
        const u16 witherInterval = mb64_btcm_has_badge(MB64_BTCM_BADGE_BRITTLE)
            ? config->brittle_wither_interval_frames
            : config->wither_interval_frames;
        sMb64Btcm.witherTimer++;
        if (sMb64Btcm.witherTimer >= witherInterval) {
            sMb64Btcm.witherTimer = 0;
            m->health = m->health > 0x100 ? m->health - 0x100 : 0xFF;
        }
    } else {
        sMb64Btcm.witherTimer = 0;
    }

    sMb64Btcm.regenTimer++;
    if (sMb64Btcm.regenTimer < config->regen_interval_frames) {
        return;
    }
    sMb64Btcm.regenTimer = 0;
    if (mb64_btcm_has_badge(MB64_BTCM_BADGE_HP) &&
        m->health < config->max_health * 0xFF && sMb64Btcm.mana > 0) {
        sMb64Btcm.mana--;
        m->health += 0xFF;
        if (m->health > config->initial_health) {
            m->health = config->initial_health;
        }
    }
    if (mb64_btcm_has_badge(MB64_BTCM_BADGE_MANA) &&
        sMb64Btcm.mana < config->max_mana && m->health > 0x1FE) {
        sMb64Btcm.mana++;
        m->health -= 0xFF;
    }
}

int mb64_btcm_apply_coin(struct MarioState *m, struct Object *coin) {
    if (!sMb64Btcm.active || m == NULL || coin == NULL || m != &gMarioStates[0]) {
        return FALSE;
    }

    const int healMultiplier = mb64_btcm_has_badge(MB64_BTCM_BADGE_HEAL) ? 2 : 1;
    if (coin->oMb64AuthoredType == MB64_OBJECT_TYPE_GREEN_COIN ||
        coin->oDamageOrCoinValue == 3) {
        m->healCounter += 16 * healMultiplier;
        sMb64Btcm.mana = mb64_btcm_clamp_mana(sMb64Btcm.mana + healMultiplier);
    } else {
        m->healCounter += 4 * healMultiplier;
    }

    if (mb64_btcm_has_badge(MB64_BTCM_BADGE_GREED) && sMb64Btcm.mana > 0) {
        coin->oDamageOrCoinValue *= 2;
        sMb64Btcm.greedCoinCounter = (sMb64Btcm.greedCoinCounter + 1) % 4;
        if (sMb64Btcm.greedCoinCounter == 3) {
            sMb64Btcm.mana--;
        }
    }
    return TRUE;
}

int mb64_btcm_apply_breaststroke(struct MarioState *m, s16 *swimStrength) {
    if (!sMb64Btcm.active || m == NULL || swimStrength == NULL ||
        m != &gMarioStates[0] || !mb64_btcm_has_badge(MB64_BTCM_BADGE_FINS)) {
        return FALSE;
    }
    m->forwardVel += mb64_btcm_fins_breaststroke_acceleration(
        (u16)m->actionTimer, sMb64Btcm.equippedBadges);
    return TRUE;
}

void mb64_btcm_apply_fins_strength(struct MarioState *m, s16 *swimStrength) {
    if (!sMb64Btcm.active || m == NULL || swimStrength == NULL ||
        m != &gMarioStates[0] || !mb64_btcm_has_badge(MB64_BTCM_BADGE_FINS)) {
        return;
    }
    *swimStrength = (s16)mb64_btcm_fins_swim_strength(
        sMb64Btcm.equippedBadges, (u16)*swimStrength);
}

int mb64_btcm_apply_flutter_kick(struct MarioState *m, s16 *swimStrength) {
    if (!sMb64Btcm.active || m == NULL || swimStrength == NULL ||
        m != &gMarioStates[0] || !mb64_btcm_has_badge(MB64_BTCM_BADGE_FINS)) {
        return FALSE;
    }
    m->forwardVel = mb64_btcm_fins_flutter_speed(
        sMb64Btcm.equippedBadges, m->forwardVel);
    *swimStrength = (s16)mb64_btcm_fins_swim_strength(
        sMb64Btcm.equippedBadges, (u16)*swimStrength);
    return TRUE;
}

u8 mb64_btcm_mario_squish_hurt_delta(struct MarioState *m) {
    const u8 capOn = m != NULL && (m->flags & MARIO_CAP_ON_HEAD) != 0;
    const u32 badges = sMb64Btcm.active && m == &gMarioStates[0]
        ? sMb64Btcm.equippedBadges : 0;
    return mb64_btcm_squish_hurt_delta(badges, capOn);
}

void mb64_btcm_update_coin_magnet(struct Object *coin) {
    if (!sMb64Btcm.active || coin == NULL || gMarioObject == NULL ||
        !mb64_btcm_coin_magnet_enabled(sMb64Btcm.equippedBadges)) {
        return;
    }
    coin->oMoveAngleYaw = obj_angle_to_object(coin, gMarioObject);
}

void mb64_btcm_render_hud(void) {
    if (!sMb64Btcm.active || gMarioState == NULL) {
        return;
    }

    const mb64_btcm_config_t *config = mb64_btcm_config();
    const mb64_btcm_hud_spec_t *hud = mb64_btcm_hud_spec();
    const u8 health = mb64_btcm_health_segments((u16)gMarioState->health);
    const s32 top = SCREEN_HEIGHT - hud->glyph_size - hud->health_baseline;
    const s32 manaTop = SCREEN_HEIGHT - hud->glyph_size - hud->mana_baseline;
    gSPDisplayList(gDisplayListHead++, dl_hud_img_begin);
    for (s32 segment = config->max_health - 1; segment >= 0; segment--) {
        const s32 left = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(hud->left_edge) +
            segment * hud->segment_spacing;
        render_hud_tex_lut(left, top, (u8 *)(segment < health
            ? sMb64BtcmHealthSegment : sMb64BtcmEmptySegment));
    }
    for (s32 segment = config->max_mana - 1; segment >= 0; segment--) {
        const s32 left = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(hud->left_edge) +
            segment * hud->segment_spacing;
        render_hud_tex_lut(left, manaTop, (u8 *)(segment < sMb64Btcm.mana
            ? sMb64BtcmManaSegment : sMb64BtcmEmptySegment));
    }
    gSPDisplayList(gDisplayListHead++, dl_hud_img_end);
}

struct Mb64BtcmE2eProbe mb64_btcm_run_e2e_probe(struct MarioState *m, int fullHud) {
    struct Mb64BtcmE2eProbe probe = { 0 };
    if (!sMb64Btcm.active || m == NULL || m != &gMarioStates[0] || gMarioObject == NULL) {
        return probe;
    }

    for (u8 badge = 0; badge < MB64_BTCM_BADGE_COUNT; badge++) {
        probe.icon_count += mb64_badge_icon_table[badge] != NULL;
    }

    const u32 hollandBadges = (1u << MB64_BTCM_BADGE_FINS) |
        (1u << MB64_BTCM_BADGE_MAGNET) |
        (1u << MB64_BTCM_BADGE_SQUISH);
    sMb64Btcm.equippedBadges = hollandBadges;
    probe.authored_badges = mb64_btcm_has_badge(MB64_BTCM_BADGE_FINS) +
        mb64_btcm_has_badge(MB64_BTCM_BADGE_MAGNET) +
        mb64_btcm_has_badge(MB64_BTCM_BADGE_SQUISH);
    const u32 savedActionTimer = m->actionTimer;
    const f32 savedForwardVel = m->forwardVel;
    s16 swimStrength = 160;
    m->actionTimer = 5;
    m->forwardVel = 0.0f;
    mb64_btcm_apply_breaststroke(m, &swimStrength);
    probe.fins_early_acceleration = (u8)m->forwardVel;
    mb64_btcm_apply_fins_strength(m, &swimStrength);
    probe.fins_strength = (u16)swimStrength;
    m->actionTimer = 9;
    m->forwardVel = 0.0f;
    mb64_btcm_apply_breaststroke(m, &swimStrength);
    probe.fins_late_acceleration = (u8)m->forwardVel;
    swimStrength = 160;
    m->forwardVel = 12.0f;
    mb64_btcm_apply_flutter_kick(m, &swimStrength);
    probe.fins_flutter_speed = (u16)m->forwardVel;
    probe.squish_hurt_delta = mb64_btcm_mario_squish_hurt_delta(m);

    struct Object coin = { 0 };
    coin.oPosX = gMarioObject->oPosX - 300.0f;
    coin.oPosY = gMarioObject->oPosY;
    coin.oPosZ = gMarioObject->oPosZ + 120.0f;
    coin.oMoveAngleYaw = 0;
    const s16 expectedMagnetYaw = obj_angle_to_object(&coin, gMarioObject);
    sMb64Btcm.mana = 3;
    mb64_btcm_update_coin_magnet(&coin);
    probe.magnet_enabled = coin.oMoveAngleYaw == expectedMagnetYaw;
    probe.magnet_mana_unchanged = sMb64Btcm.mana == 3;
    m->actionTimer = savedActionTimer;
    m->forwardVel = savedForwardVel;

    m->health = 0x480;
    m->hurtCounter = 0;
    probe.health_segments = mb64_btcm_health_segments((u16)m->health);
    probe.mana_segments = sMb64Btcm.mana;
    probe.passed = probe.icon_count == MB64_BTCM_BADGE_COUNT &&
        probe.health_segments == 4 && probe.mana_segments == 3 &&
        probe.authored_badges == 3 &&
        probe.fins_early_acceleration == 10 && probe.fins_late_acceleration == 30 &&
        probe.fins_strength == 1000 && probe.fins_flutter_speed == 200 &&
        probe.squish_hurt_delta == 0 && probe.magnet_enabled &&
        probe.magnet_mana_unchanged;
    if (fullHud) {
        m->health = mb64_btcm_config()->initial_health;
        sMb64Btcm.mana = mb64_btcm_config()->max_mana;
    }
    return probe;
}
