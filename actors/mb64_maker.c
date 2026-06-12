#include <PR/ultratypes.h>
#include <PR/gbi.h>

#include "macros.h"
#include "surface_terrains.h"
#include "types.h"
#include "make_const_nonconst.h"

#include "maker/model.inc.c"
#include "woodplat/model.inc.c"
#include "woodplat/collision.inc.c"
#include "fatplat/model.inc.c"
#include "noteblock/model.inc.c"
#include "noteblock/collision.inc.c"
#include "conveyor/model.inc.c"
#include "conveyor/collision.inc.c"
#include "conveyor_half/model.inc.c"
#include "conveyor_half/collision.inc.c"
#include "conveyor_slope/model.inc.c"
#include "conveyor_slope/collision.inc.c"
#include "conveyor_dslope/model.inc.c"
#include "conveyor_dslope/collision.inc.c"
#include "motos/model.inc.c"
#include "motos/anims/anim.inc.c"
#include "Rex/model.inc.c"
#include "Rex/anims/data.inc.c"
#include "Rex/anims/table.inc.c"
#include "podoboo/model.inc.c"
#include "crab/model.inc.c"
#include "crab_anims/anims/data.inc.c"
#include "crab_anims/anims/table.inc.c"
#include "Hammerbro/model.inc.c"
#include "Hammerbro/anims/data.inc.c"
#include "Hammerbro/anims/table.inc.c"
#include "hammer/model.inc.c"
#include "chicken/model.inc.c"
#include "chicken/anims/data.inc.c"
#include "chicken/anims/table.inc.c"
#include "badge/model.inc.c"
#include "rfbox/model.inc.c"
#include "showrunner/model.inc.c"
#include "showrunner/anims/data.inc.c"
#include "showrunner/anims/table.inc.c"
#include "srspike/model.inc.c"
#include "srball_1/model.inc.c"
#include "srball_2/model.inc.c"
#include "crowbar/model.inc.c"
#include "billmask/model.inc.c"
#include "moleman3/model.inc.c"
#include "moleman3/anims/data.inc.c"
#include "moleman3/anims/table.inc.c"
#include "cobie2/model.inc.c"
#include "cobie2/anims/data.inc.c"
#include "cobie2/anims/table.inc.c"
#include "gooner/model.inc.c"
#include "gooner/collision.inc.c"
#include "imbuet/model.inc.c"

#define coin_seg3_dl_start mb64_coin_seg3_dl_start
#define coin_seg3_dl_end mb64_coin_seg3_dl_end
#define coin_seg3_texture_front mb64_coin_seg3_texture_front
#define coin_seg3_texture_tilt_right mb64_coin_seg3_texture_tilt_right
#define coin_seg3_texture_side mb64_coin_seg3_texture_side
#define coin_seg3_texture_tilt_left mb64_coin_seg3_texture_tilt_left
#define coin_dl_start1 mb64_coin_dl_start1
#define coin_dl_start2 mb64_coin_dl_start2
#define coin_dl_start3 mb64_coin_dl_start3
#define coin_dl_start4 mb64_coin_dl_start4
#define coin_seg3_sub_dl_begin mb64_coin_seg3_sub_dl_begin
#define coin_seg3_sub_dl_end mb64_coin_seg3_sub_dl_end
#define coin_seg3_dl_yellow_0 mb64_coin_seg3_dl_yellow_0
#define coin_seg3_dl_yellow_22_5 mb64_coin_seg3_dl_yellow_22_5
#define coin_seg3_dl_yellow_45 mb64_coin_seg3_dl_yellow_45
#define coin_seg3_dl_yellow_67_5 mb64_coin_seg3_dl_yellow_67_5
#define coin_seg3_dl_yellow_90 mb64_coin_seg3_dl_yellow_90
#define coin_seg3_dl_yellow_67_5_r mb64_coin_seg3_dl_yellow_67_5_r
#define coin_seg3_dl_yellow_45_r mb64_coin_seg3_dl_yellow_45_r
#define coin_seg3_dl_yellow_22_5_r mb64_coin_seg3_dl_yellow_22_5_r
#define coin_seg3_dl_blue_0 mb64_coin_seg3_dl_blue_0
#define coin_seg3_dl_blue_22_5 mb64_coin_seg3_dl_blue_22_5
#define coin_seg3_dl_blue_45 mb64_coin_seg3_dl_blue_45
#define coin_seg3_dl_blue_67_5 mb64_coin_seg3_dl_blue_67_5
#define coin_seg3_dl_blue_90 mb64_coin_seg3_dl_blue_90
#define coin_seg3_dl_blue_67_5_r mb64_coin_seg3_dl_blue_67_5_r
#define coin_seg3_dl_blue_45_r mb64_coin_seg3_dl_blue_45_r
#define coin_seg3_dl_blue_22_5_r mb64_coin_seg3_dl_blue_22_5_r
#define coin_seg3_dl_red_0 mb64_coin_seg3_dl_red_0
#define coin_seg3_dl_red_22_5 mb64_coin_seg3_dl_red_22_5
#define coin_seg3_dl_red_45 mb64_coin_seg3_dl_red_45
#define coin_seg3_dl_red_67_5 mb64_coin_seg3_dl_red_67_5
#define coin_seg3_dl_red_90 mb64_coin_seg3_dl_red_90
#define coin_seg3_dl_red_67_5_r mb64_coin_seg3_dl_red_67_5_r
#define coin_seg3_dl_red_45_r mb64_coin_seg3_dl_red_45_r
#define coin_seg3_dl_red_22_5_r mb64_coin_seg3_dl_red_22_5_r
#define coin_seg3_dl_secret_0 mb64_coin_seg3_dl_secret_0
#define coin_seg3_dl_secret_22_5 mb64_coin_seg3_dl_secret_22_5
#define coin_seg3_dl_secret_45 mb64_coin_seg3_dl_secret_45
#define coin_seg3_dl_secret_67_5 mb64_coin_seg3_dl_secret_67_5
#define coin_seg3_dl_secret_90 mb64_coin_seg3_dl_secret_90
#define coin_seg3_dl_secret_67_5_r mb64_coin_seg3_dl_secret_67_5_r
#define coin_seg3_dl_secret_45_r mb64_coin_seg3_dl_secret_45_r
#define coin_seg3_dl_secret_22_5_r mb64_coin_seg3_dl_secret_22_5_r
#define coin_seg3_dl_green_0 mb64_coin_seg3_dl_green_0
#define coin_seg3_dl_green_22_5 mb64_coin_seg3_dl_green_22_5
#define coin_seg3_dl_green_45 mb64_coin_seg3_dl_green_45
#define coin_seg3_dl_green_67_5 mb64_coin_seg3_dl_green_67_5
#define coin_seg3_dl_green_90 mb64_coin_seg3_dl_green_90
#define coin_seg3_dl_green_67_5_r mb64_coin_seg3_dl_green_67_5_r
#define coin_seg3_dl_green_45_r mb64_coin_seg3_dl_green_45_r
#define coin_seg3_dl_green_22_5_r mb64_coin_seg3_dl_green_22_5_r
#define coin_seg3_dl_yellow_front mb64_coin_seg3_dl_yellow_front
#define coin_seg3_dl_yellow_tilt_right mb64_coin_seg3_dl_yellow_tilt_right
#define coin_seg3_dl_yellow_side mb64_coin_seg3_dl_yellow_side
#define coin_seg3_dl_yellow_tilt_left mb64_coin_seg3_dl_yellow_tilt_left
#define coin_seg3_dl_blue_front mb64_coin_seg3_dl_blue_front
#define coin_seg3_dl_blue_tilt_right mb64_coin_seg3_dl_blue_tilt_right
#define coin_seg3_dl_blue_side mb64_coin_seg3_dl_blue_side
#define coin_seg3_dl_blue_tilt_left mb64_coin_seg3_dl_blue_tilt_left
#define coin_seg3_dl_red_front mb64_coin_seg3_dl_red_front
#define coin_seg3_dl_red_tilt_right mb64_coin_seg3_dl_red_tilt_right
#define coin_seg3_dl_red_side mb64_coin_seg3_dl_red_side
#define coin_seg3_dl_red_tilt_left mb64_coin_seg3_dl_red_tilt_left
#define coin_seg3_dl_green_front mb64_coin_seg3_dl_green_front
#define coin_seg3_dl_green_tilt_right mb64_coin_seg3_dl_green_tilt_right
#define coin_seg3_dl_green_side mb64_coin_seg3_dl_green_side
#define coin_seg3_dl_green_tilt_left mb64_coin_seg3_dl_green_tilt_left
#define IA8_30FPS_COINS
#include "mb64_coin/model.inc.c"
#undef IA8_30FPS_COINS

const Gfx mb64_coin_texture_setup_0[] = {
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_8b, 64, coin_seg3_texture_0_ia8),
    gsSPEndDisplayList(),
};

const Gfx mb64_coin_texture_setup_22_5[] = {
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_8b, 64, coin_seg3_texture_22_5_ia8),
    gsSPEndDisplayList(),
};

const Gfx mb64_coin_texture_setup_45[] = {
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_8b, 64, coin_seg3_texture_45_ia8),
    gsSPEndDisplayList(),
};

const Gfx mb64_coin_texture_setup_67_5[] = {
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_8b, 64, coin_seg3_texture_67_5_ia8),
    gsSPEndDisplayList(),
};

const Gfx mb64_coin_texture_setup_90[] = {
    gsDPSetTextureImage(G_IM_FMT_IA, G_IM_SIZ_8b, 64, coin_seg3_texture_90_ia8),
    gsSPEndDisplayList(),
};

#undef coin_seg3_dl_green_tilt_left
#undef coin_seg3_dl_green_side
#undef coin_seg3_dl_green_tilt_right
#undef coin_seg3_dl_green_front
#undef coin_seg3_dl_red_tilt_left
#undef coin_seg3_dl_red_side
#undef coin_seg3_dl_red_tilt_right
#undef coin_seg3_dl_red_front
#undef coin_seg3_dl_blue_tilt_left
#undef coin_seg3_dl_blue_side
#undef coin_seg3_dl_blue_tilt_right
#undef coin_seg3_dl_blue_front
#undef coin_seg3_dl_yellow_tilt_left
#undef coin_seg3_dl_yellow_side
#undef coin_seg3_dl_yellow_tilt_right
#undef coin_seg3_dl_yellow_front
#undef coin_seg3_dl_green_22_5_r
#undef coin_seg3_dl_green_45_r
#undef coin_seg3_dl_green_67_5_r
#undef coin_seg3_dl_green_90
#undef coin_seg3_dl_green_67_5
#undef coin_seg3_dl_green_45
#undef coin_seg3_dl_green_22_5
#undef coin_seg3_dl_green_0
#undef coin_seg3_dl_secret_22_5_r
#undef coin_seg3_dl_secret_45_r
#undef coin_seg3_dl_secret_67_5_r
#undef coin_seg3_dl_secret_90
#undef coin_seg3_dl_secret_67_5
#undef coin_seg3_dl_secret_45
#undef coin_seg3_dl_secret_22_5
#undef coin_seg3_dl_secret_0
#undef coin_seg3_dl_red_22_5_r
#undef coin_seg3_dl_red_45_r
#undef coin_seg3_dl_red_67_5_r
#undef coin_seg3_dl_red_90
#undef coin_seg3_dl_red_67_5
#undef coin_seg3_dl_red_45
#undef coin_seg3_dl_red_22_5
#undef coin_seg3_dl_red_0
#undef coin_seg3_dl_blue_22_5_r
#undef coin_seg3_dl_blue_45_r
#undef coin_seg3_dl_blue_67_5_r
#undef coin_seg3_dl_blue_90
#undef coin_seg3_dl_blue_67_5
#undef coin_seg3_dl_blue_45
#undef coin_seg3_dl_blue_22_5
#undef coin_seg3_dl_blue_0
#undef coin_seg3_dl_yellow_22_5_r
#undef coin_seg3_dl_yellow_45_r
#undef coin_seg3_dl_yellow_67_5_r
#undef coin_seg3_dl_yellow_90
#undef coin_seg3_dl_yellow_67_5
#undef coin_seg3_dl_yellow_45
#undef coin_seg3_dl_yellow_22_5
#undef coin_seg3_dl_yellow_0
#undef coin_seg3_sub_dl_end
#undef coin_seg3_sub_dl_begin
#undef coin_dl_start4
#undef coin_dl_start3
#undef coin_dl_start2
#undef coin_dl_start1
#undef coin_seg3_texture_tilt_left
#undef coin_seg3_texture_side
#undef coin_seg3_texture_tilt_right
#undef coin_seg3_texture_front
#undef coin_seg3_dl_end
#undef coin_seg3_dl_start

#define toad_seg6_dl_06007300 mb64_maker_toad_seg6_dl_06007300
#define toad_seg6_dl_06007498 mb64_maker_toad_seg6_dl_06007498
#define toad_seg6_dl_060076C0 mb64_maker_toad_seg6_dl_060076C0
#define toad_seg6_dl_06007710 mb64_maker_toad_seg6_dl_06007710
#define toad_seg6_us_dl_06007788 mb64_maker_toad_seg6_us_dl_06007788
#define toad_seg6_dl_06007960 mb64_maker_toad_seg6_dl_06007960
#define toad_seg6_dl_06007A48 mb64_maker_toad_seg6_dl_06007A48
#define toad_seg6_us_dl_06007B00 mb64_maker_toad_seg6_us_dl_06007B00
#define toad_seg6_dl_06007D10 mb64_maker_toad_seg6_dl_06007D10
#define toad_seg6_dl_06007EB0 mb64_maker_toad_seg6_dl_06007EB0
#define toad_seg6_dl_060080C0 mb64_maker_toad_seg6_dl_060080C0
#define toad_seg6_dl_060081F8 mb64_maker_toad_seg6_dl_060081F8
#define toad_seg6_dl_060083E8 mb64_maker_toad_seg6_dl_060083E8
#define toad_seg6_dl_06008520 mb64_maker_toad_seg6_dl_06008520
#define toad_seg6_us_dl_06008608 mb64_maker_toad_seg6_us_dl_06008608
#define toad_seg6_dl_06008748 mb64_maker_toad_seg6_dl_06008748
#define toad_seg6_dl_06008890 mb64_maker_toad_seg6_dl_06008890
#define toad_seg6_dl_06008A90 mb64_maker_toad_seg6_dl_06008A90
#define toad_seg6_dl_06008BD8 mb64_maker_toad_seg6_dl_06008BD8
#define toad_seg6_anims_0600FB58 mb64_maker_toad_seg6_anims_0600FB58
#include "mb64_toad/model.inc.c"
#include "mb64_toad/anims/data.inc.c"
#include "mb64_toad/anims/table.inc.c"
#undef toad_seg6_anims_0600FB58
#undef toad_seg6_dl_06008BD8
#undef toad_seg6_dl_06008A90
#undef toad_seg6_dl_06008890
#undef toad_seg6_dl_06008748
#undef toad_seg6_us_dl_06008608
#undef toad_seg6_dl_06008520
#undef toad_seg6_dl_060083E8
#undef toad_seg6_dl_060081F8
#undef toad_seg6_dl_060080C0
#undef toad_seg6_dl_06007EB0
#undef toad_seg6_dl_06007D10
#undef toad_seg6_us_dl_06007B00
#undef toad_seg6_dl_06007A48
#undef toad_seg6_dl_06007960
#undef toad_seg6_us_dl_06007788
#undef toad_seg6_dl_06007710
#undef toad_seg6_dl_060076C0
#undef toad_seg6_dl_06007498
#undef toad_seg6_dl_06007300

#define penguin_seg5_sub_dl_eyes_model mb64_maker_penguin_seg5_sub_dl_eyes_model
#define penguin_seg5_sub_dl_beak_model mb64_maker_penguin_seg5_sub_dl_beak_model
#define penguin_seg5_sub_dl_head_model mb64_maker_penguin_seg5_sub_dl_head_model
#define penguin_seg5_sub_dl_head_begin mb64_maker_penguin_seg5_sub_dl_head_begin
#define penguin_seg5_dl_head mb64_maker_penguin_seg5_dl_head
#define penguin_seg5_dl_head_eyes_open mb64_maker_penguin_seg5_dl_head_eyes_open
#define penguin_seg5_dl_head_eyes_half_closed mb64_maker_penguin_seg5_dl_head_eyes_half_closed
#define penguin_seg5_dl_head_eyes_closed mb64_maker_penguin_seg5_dl_head_eyes_closed
#define penguin_seg5_dl_head_eyes_angry mb64_maker_penguin_seg5_dl_head_eyes_angry
#define penguin_seg5_dl_head_eyes_sad mb64_maker_penguin_seg5_dl_head_eyes_sad
#define penguin_seg5_dl_05007198 mb64_maker_penguin_seg5_dl_05007198
#define penguin_seg5_dl_050071E8 mb64_maker_penguin_seg5_dl_050071E8
#define penguin_seg5_dl_05007238 mb64_maker_penguin_seg5_dl_05007238
#define penguin_seg5_dl_050072C8 mb64_maker_penguin_seg5_dl_050072C8
#define penguin_seg5_dl_05007358 mb64_maker_penguin_seg5_dl_05007358
#define penguin_seg5_dl_05007540 mb64_maker_penguin_seg5_dl_05007540
#define penguin_seg5_collision_05008B88 mb64_maker_penguin_seg5_collision_05008B88
#define penguin_seg5_anims_05008B74 mb64_maker_penguin_seg5_anims_05008B74
#include "mb64_penguin/model.inc.c"
#include "mb64_penguin/collision.inc.c"
#include "mb64_penguin/anims/data.inc.c"
#include "mb64_penguin/anims/table.inc.c"
#undef penguin_seg5_anims_05008B74
#undef penguin_seg5_collision_05008B88
#undef penguin_seg5_dl_05007540
#undef penguin_seg5_dl_05007358
#undef penguin_seg5_dl_050072C8
#undef penguin_seg5_dl_05007238
#undef penguin_seg5_dl_050071E8
#undef penguin_seg5_dl_05007198
#undef penguin_seg5_dl_head_eyes_sad
#undef penguin_seg5_dl_head_eyes_angry
#undef penguin_seg5_dl_head_eyes_closed
#undef penguin_seg5_dl_head_eyes_half_closed
#undef penguin_seg5_dl_head_eyes_open
#undef penguin_seg5_dl_head
#undef penguin_seg5_sub_dl_head_begin
#undef penguin_seg5_sub_dl_head_model
#undef penguin_seg5_sub_dl_beak_model
#undef penguin_seg5_sub_dl_eyes_model

#define ukiki_seg5_dl_0500B040 mb64_maker_ukiki_seg5_dl_0500B040
#define ukiki_seg5_dl_0500B1D8 mb64_maker_ukiki_seg5_dl_0500B1D8
#define ukiki_seg5_dl_0500B278 mb64_maker_ukiki_seg5_dl_0500B278
#define ukiki_seg5_dl_0500B2B8 mb64_maker_ukiki_seg5_dl_0500B2B8
#define ukiki_seg5_dl_0500B2E8 mb64_maker_ukiki_seg5_dl_0500B2E8
#define ukiki_seg5_dl_0500B310 mb64_maker_ukiki_seg5_dl_0500B310
#define ukiki_seg5_dl_0500B660 mb64_maker_ukiki_seg5_dl_0500B660
#define ukiki_seg5_dl_0500B7E8 mb64_maker_ukiki_seg5_dl_0500B7E8
#define ukiki_seg5_dl_0500B820 mb64_maker_ukiki_seg5_dl_0500B820
#define ukiki_seg5_dl_0500B920 mb64_maker_ukiki_seg5_dl_0500B920
#define ukiki_seg5_dl_0500B988 mb64_maker_ukiki_seg5_dl_0500B988
#define ukiki_seg5_dl_0500BA90 mb64_maker_ukiki_seg5_dl_0500BA90
#define ukiki_seg5_dl_0500BB28 mb64_maker_ukiki_seg5_dl_0500BB28
#define ukiki_seg5_dl_0500BC10 mb64_maker_ukiki_seg5_dl_0500BC10
#define ukiki_seg5_dl_0500BC78 mb64_maker_ukiki_seg5_dl_0500BC78
#define ukiki_seg5_dl_0500BDA0 mb64_maker_ukiki_seg5_dl_0500BDA0
#define ukiki_seg5_dl_0500BE38 mb64_maker_ukiki_seg5_dl_0500BE38
#define ukiki_seg5_dl_0500BF60 mb64_maker_ukiki_seg5_dl_0500BF60
#define ukiki_seg5_dl_0500BFF8 mb64_maker_ukiki_seg5_dl_0500BFF8
#define ukiki_seg5_dl_0500C120 mb64_maker_ukiki_seg5_dl_0500C120
#define ukiki_seg5_dl_0500C1B8 mb64_maker_ukiki_seg5_dl_0500C1B8
#define ukiki_seg5_dl_0500C2D0 mb64_maker_ukiki_seg5_dl_0500C2D0
#define ukiki_seg5_dl_0500C368 mb64_maker_ukiki_seg5_dl_0500C368
#define ukiki_seg5_dl_0500C490 mb64_maker_ukiki_seg5_dl_0500C490
#define ukiki_seg5_dl_0500C528 mb64_maker_ukiki_seg5_dl_0500C528
#define ukiki_seg5_dl_0500C650 mb64_maker_ukiki_seg5_dl_0500C650
#define ukiki_seg5_dl_0500C6E8 mb64_maker_ukiki_seg5_dl_0500C6E8
#define ukiki_seg5_dl_0500C800 mb64_maker_ukiki_seg5_dl_0500C800
#define ukiki_seg5_dl_0500C898 mb64_maker_ukiki_seg5_dl_0500C898
#define ukiki_seg5_dl_0500C9B0 mb64_maker_ukiki_seg5_dl_0500C9B0
#define ukiki_seg5_dl_0500CA48 mb64_maker_ukiki_seg5_dl_0500CA48
#define ukiki_seg5_dl_0500CF68 mb64_maker_ukiki_seg5_dl_0500CF68
#define ukiki_seg5_dl_0500CFF0 mb64_maker_ukiki_seg5_dl_0500CFF0
#define ukiki_seg5_dl_0500D078 mb64_maker_ukiki_seg5_dl_0500D078
#define ukiki_seg5_dl_0500D108 mb64_maker_ukiki_seg5_dl_0500D108
#define ukiki_seg5_anims_05015784 mb64_maker_ukiki_seg5_anims_05015784
#include "mb64_ukiki/model.inc.c"
#include "mb64_ukiki/anims/data.inc.c"
#include "mb64_ukiki/anims/table.inc.c"
#undef ukiki_seg5_anims_05015784
#undef ukiki_seg5_dl_0500D108
#undef ukiki_seg5_dl_0500D078
#undef ukiki_seg5_dl_0500CFF0
#undef ukiki_seg5_dl_0500CF68
#undef ukiki_seg5_dl_0500CA48
#undef ukiki_seg5_dl_0500C9B0
#undef ukiki_seg5_dl_0500C898
#undef ukiki_seg5_dl_0500C800
#undef ukiki_seg5_dl_0500C6E8
#undef ukiki_seg5_dl_0500C650
#undef ukiki_seg5_dl_0500C528
#undef ukiki_seg5_dl_0500C490
#undef ukiki_seg5_dl_0500C368
#undef ukiki_seg5_dl_0500C2D0
#undef ukiki_seg5_dl_0500C1B8
#undef ukiki_seg5_dl_0500C120
#undef ukiki_seg5_dl_0500BFF8
#undef ukiki_seg5_dl_0500BF60
#undef ukiki_seg5_dl_0500BE38
#undef ukiki_seg5_dl_0500BDA0
#undef ukiki_seg5_dl_0500BC78
#undef ukiki_seg5_dl_0500BC10
#undef ukiki_seg5_dl_0500BB28
#undef ukiki_seg5_dl_0500BA90
#undef ukiki_seg5_dl_0500B988
#undef ukiki_seg5_dl_0500B920
#undef ukiki_seg5_dl_0500B820
#undef ukiki_seg5_dl_0500B7E8
#undef ukiki_seg5_dl_0500B660
#undef ukiki_seg5_dl_0500B310
#undef ukiki_seg5_dl_0500B2E8
#undef ukiki_seg5_dl_0500B2B8
#undef ukiki_seg5_dl_0500B278
#undef ukiki_seg5_dl_0500B1D8
#undef ukiki_seg5_dl_0500B040
