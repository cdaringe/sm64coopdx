#include <string.h>

#include "sm64.h"
#include "engine/geo_layout.h"
#include "data/dynos.c.h"
#include "actors/common1.h"
#include "actors/group1.h"
#include "actors/group2.h"
#include "actors/group5.h"
#include "actors/group6.h"
#include "actors/group7.h"
#include "actors/group15.h"
#include "actors/mb64_hammerbro/geo_header.h"
#include "actors/mb64_rex/geo_header.h"
#include "actors/mb64_badge/geo_header.h"
#include "actors/mb64_billmask/geo_header.h"
#include "actors/mb64_blaster/geo_header.h"
#include "actors/mb64_chicken/geo_header.h"
#include "actors/mb64_cobie2/geo_header.h"
#include "actors/mb64_crab/geo_header.h"
#include "actors/mb64_crowbar/geo_header.h"
#include "actors/mb64_fatplat/geo_header.h"
#include "actors/mb64_gooner/geo_header.h"
#include "actors/mb64_hammer/geo_header.h"
#include "actors/mb64_imbuet/geo_header.h"
#include "actors/mb64_metalstar/geo_header.h"
#include "actors/mb64_moleman3/geo_header.h"
#include "actors/mb64_motos/header.h"
#include "actors/mb64_maker.h"
#include "actors/mb64_onoffblock1/geo_header.h"
#include "actors/mb64_onoffblock2/geo_header.h"
#include "actors/mb64_onoffswitch/geo_header.h"
#include "actors/mb64_podoboo/geo_header.h"
#include "actors/mb64_rfbox/geo_header.h"
#include "actors/mb64_showrunner/geo_header.h"
#include "actors/mb64_spooner/geo_header.h"
#include "actors/mb64_srball_1/geo_header.h"
#include "actors/mb64_srball_2/geo_header.h"
#include "actors/mb64_srspike/geo_header.h"
#include "actors/mb64_woodplat/geo_header.h"
#include "levels/ssl/header.h"
#include "mb64_models.h"

struct Mb64ModelBinding {
    const void *asset;
    u16 loadedId;
    u8 layer;
    bool isDisplayList;
};

#define MB64_MODEL_INDEX(token) ((token) - MB64_MODEL_TOKEN_BASE)
#define MB64_MODEL_GEO(token, asset) \
    [MB64_MODEL_INDEX(token)] = { asset, MODEL_NONE, LAYER_OPAQUE, false }
#define MB64_MODEL_DL(token, asset, layer) \
    [MB64_MODEL_INDEX(token)] = { asset, MODEL_NONE, layer, true }

static struct Mb64ModelBinding sMb64Models[] = {
    MB64_MODEL_GEO(E_MODEL_MAKER_POKEY_BODY, pokey_body_part_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_POKEY_HEAD, pokey_head_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_WOODPLAT, woodplat_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_FATPLAT, fatplat_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_MOTOS, RCP_HmsEnemymotos_basedata_A),
    MB64_MODEL_GEO(E_MODEL_REX, rex_geo),
    MB64_MODEL_GEO(E_MODEL_PODOBOO, podoboo_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_CRABLET, crab_geo),
    MB64_MODEL_GEO(E_MODEL_HAMMER_BRO, HammerBroGeo),
    MB64_MODEL_GEO(E_MODEL_MAKER_CHICKEN, chicken_geo),
    MB64_MODEL_GEO(E_MODEL_BADGE, badge_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_RFBOX, rfbox_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_SHOWRUNNER, showrunner_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_CROWBAR, crowbar_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_MASK, billmask_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_MOLEMAN, moleman3_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_COBIE, cobie2_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_SHOWRUNNER_SPIKE, srspike_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_SHOWRUNNER_BALL, srball_1_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_SHOWRUNNER_BALL_2, srball_2_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_SHOWRUNNER_STAR, metalstar_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TOAD, toad_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TUXIE, penguin_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_UKIKI, ukiki_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_1, mb64_bubbly_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_2, mb64_palm_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_3, mb64_spiky_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_4, mb64_snow_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_5, mb64_farm_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_TREE_6, mb64_dead_tree_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_PIPE, warp_pipe_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_GRINDEL, ssl_geo_000734),
    MB64_MODEL_GEO(E_MODEL_MAKER_FIREBAR, spooner_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_FLAMETHROWER, gooner_geo),
    MB64_MODEL_GEO(E_MODEL_MAKER_IMBUE_TRIGGER, imbuet_geo),
    MB64_MODEL_DL(E_MODEL_MB64_BULLET_BILL, bullet_bill_seg5_dl_0500E8A8, LAYER_OPAQUE),
    MB64_MODEL_GEO(E_MODEL_MB64_ONOFF_SWITCH, onoffswitch_geo),
    MB64_MODEL_GEO(E_MODEL_MB64_ONOFF_BLOCK_OFF, onoffblock1_geo),
    MB64_MODEL_GEO(E_MODEL_MB64_ONOFF_BLOCK_ON, onoffblock2_geo),
    MB64_MODEL_GEO(E_MODEL_MB64_BILL_MAKER, blaster_geo),
    MB64_MODEL_GEO(E_MODEL_MB64_HAMMER, hammer_geo),
};

bool mb64_model_token_is_private(s32 token) {
    return token >= MB64_MODEL_TOKEN_BASE && token < MB64_MODEL_TOKEN_COUNT;
}

static u16 mb64_model_load_internal(enum Mb64ModelToken token, bool fresh) {
    if (!mb64_model_token_is_private(token)) {
        return MODEL_NONE;
    }
    struct Mb64ModelBinding *binding = &sMb64Models[MB64_MODEL_INDEX(token)];
    if (!fresh && binding->loadedId != MODEL_NONE) {
        return binding->loadedId;
    }
    u32 id = MODEL_NONE;
    if (binding->isDisplayList) {
        dynos_model_load_dl(&id, MODEL_POOL_SESSION, binding->layer, (void *)binding->asset);
    } else {
        dynos_model_load_geo(&id, MODEL_POOL_SESSION, (void *)binding->asset, !fresh);
    }
    if (!fresh) {
        binding->loadedId = (u16)id;
    }
    return (u16)id;
}

u16 mb64_model_load(enum Mb64ModelToken token) {
    return mb64_model_load_internal(token, false);
}

u16 mb64_model_load_fresh(enum Mb64ModelToken token) {
    return mb64_model_load_internal(token, true);
}

void mb64_models_clear(void) {
    for (u32 i = 0; i < sizeof(sMb64Models) / sizeof(sMb64Models[0]); i++) {
        sMb64Models[i].loadedId = MODEL_NONE;
    }
}
