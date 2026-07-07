#ifndef GROUP2_H
#define GROUP2_H

#include "types.h"

Gfx *geo_set_color_env(s32 callContext, struct GraphNode *node, void *context);

// blargg
extern const GeoLayout blargg_geo[];
extern const Gfx blargg_seg5_dl_050058D0[];
extern const Gfx blargg_seg5_dl_05005A60[];
extern const Gfx blargg_seg5_dl_05005D00[];
extern const struct AnimationTable blargg_seg5_anims_0500616C;

// bully
extern const GeoLayout bully_geo[];
extern const GeoLayout bully_boss_geo[];
extern const Gfx bully_seg5_dl_050002E0[];
extern const Gfx bully_seg5_dl_05000398[];
extern const Gfx bully_seg5_dl_05003708[];
extern const Gfx bully_seg5_dl_050037A0[];
extern const Gfx bully_seg5_dl_05003878[];
extern const Gfx bully_seg5_dl_05003CD0[];
extern const Gfx bully_seg5_dl_05003D08[];
extern const Gfx bully_seg5_dl_05003D40[];
extern const Gfx bully_seg5_dl_05003E38[];
extern const Gfx bully_seg5_dl_05003E70[];
extern const Gfx bully_seg5_dl_05003EA8[];
extern const Gfx bully_seg5_dl_05003F80[];
extern const Gfx bully_seg5_dl_05003FC8[];
extern const struct AnimationTable bully_seg5_anims_0500470C;

// MB64 on/off switch actors
#include "onoffswitch/geo_header.h"
#include "onoffblock1/geo_header.h"
#include "onoffblock2/geo_header.h"
#include "onoffbutton/geo_header.h"
#include "onoffbutton/collision_header.h"
#include "onoffblock/collision_header.h"
#include "blaster/geo_header.h"
#include "blaster/collision_header.h"
#include "loopingp/geo_header.h"
#include "loopingp/collision_header.h"
#include "woodplat/geo_header.h"
#include "woodplat/collision_header.h"
#include "fatplat/geo_header.h"
#include "noteblock/geo_header.h"
#include "noteblock/collision_header.h"
#include "conveyor/geo_header.h"
#include "conveyor/collision_header.h"
#include "conveyor_half/geo_header.h"
#include "conveyor_half/collision_header.h"
#include "conveyor_slope/geo_header.h"
#include "conveyor_slope/collision_header.h"
#include "conveyor_dslope/geo_header.h"
#include "conveyor_dslope/collision_header.h"
#include "motos/header.h"
#include "Rex/geo_header.h"
#include "podoboo/geo_header.h"
#include "crab/geo_header.h"
#include "Hammerbro/geo_header.h"
#include "hammer/geo_header.h"
#include "chicken/geo_header.h"
#include "badge/geo_header.h"
#include "rfbox/geo_header.h"
#include "timedbox/geo_header.h"
#include "showrunner/geo_header.h"
#include "srspike/geo_header.h"
#include "srball_1/geo_header.h"
#include "srball_2/geo_header.h"
#include "metalstar/geo_header.h"
#include "crowbar/geo_header.h"
#include "billmask/geo_header.h"
#include "moleman3/geo_header.h"
#include "cobie2/geo_header.h"
#include "gooner/geo_header.h"
#include "spooner/geo_header.h"
#include "spooner/collision_header.h"
#include "imbuet/geo_header.h"
extern const GeoLayout mb64_green_coin_geo[];
extern const Gfx mb64_coin_seg3_dl_yellow_0[];
extern const Gfx mb64_coin_seg3_dl_yellow_22_5[];
extern const Gfx mb64_coin_seg3_dl_yellow_45[];
extern const Gfx mb64_coin_seg3_dl_yellow_67_5[];
extern const Gfx mb64_coin_seg3_dl_yellow_90[];
extern const Gfx mb64_coin_seg3_dl_yellow_67_5_r[];
extern const Gfx mb64_coin_seg3_dl_yellow_45_r[];
extern const Gfx mb64_coin_seg3_dl_yellow_22_5_r[];
extern const Gfx mb64_coin_seg3_dl_blue_0[];
extern const Gfx mb64_coin_seg3_dl_blue_22_5[];
extern const Gfx mb64_coin_seg3_dl_blue_45[];
extern const Gfx mb64_coin_seg3_dl_blue_67_5[];
extern const Gfx mb64_coin_seg3_dl_blue_90[];
extern const Gfx mb64_coin_seg3_dl_blue_67_5_r[];
extern const Gfx mb64_coin_seg3_dl_blue_45_r[];
extern const Gfx mb64_coin_seg3_dl_blue_22_5_r[];
extern const Gfx mb64_coin_seg3_dl_red_0[];
extern const Gfx mb64_coin_seg3_dl_red_22_5[];
extern const Gfx mb64_coin_seg3_dl_red_45[];
extern const Gfx mb64_coin_seg3_dl_red_67_5[];
extern const Gfx mb64_coin_seg3_dl_red_90[];
extern const Gfx mb64_coin_seg3_dl_red_67_5_r[];
extern const Gfx mb64_coin_seg3_dl_red_45_r[];
extern const Gfx mb64_coin_seg3_dl_red_22_5_r[];
extern const Gfx mb64_coin_seg3_dl_secret_0[];
extern const Gfx mb64_coin_seg3_dl_secret_22_5[];
extern const Gfx mb64_coin_seg3_dl_secret_45[];
extern const Gfx mb64_coin_seg3_dl_secret_67_5[];
extern const Gfx mb64_coin_seg3_dl_secret_90[];
extern const Gfx mb64_coin_seg3_dl_secret_67_5_r[];
extern const Gfx mb64_coin_seg3_dl_secret_45_r[];
extern const Gfx mb64_coin_seg3_dl_secret_22_5_r[];
extern const Gfx mb64_coin_seg3_dl_green_0[];
extern const Gfx mb64_coin_seg3_dl_green_22_5[];
extern const Gfx mb64_coin_seg3_dl_green_45[];
extern const Gfx mb64_coin_seg3_dl_green_67_5[];
extern const Gfx mb64_coin_seg3_dl_green_90[];
extern const Gfx mb64_coin_seg3_dl_green_67_5_r[];
extern const Gfx mb64_coin_seg3_dl_green_45_r[];
extern const Gfx mb64_coin_seg3_dl_green_22_5_r[];
extern const Gfx mb64_coin_seg3_dl_yellow_front[];
extern const Gfx mb64_coin_seg3_dl_yellow_tilt_right[];
extern const Gfx mb64_coin_seg3_dl_yellow_side[];
extern const Gfx mb64_coin_seg3_dl_yellow_tilt_left[];
extern const Gfx mb64_coin_seg3_dl_blue_front[];
extern const Gfx mb64_coin_seg3_dl_blue_tilt_right[];
extern const Gfx mb64_coin_seg3_dl_blue_side[];
extern const Gfx mb64_coin_seg3_dl_blue_tilt_left[];
extern const Gfx mb64_coin_seg3_dl_red_front[];
extern const Gfx mb64_coin_seg3_dl_red_tilt_right[];
extern const Gfx mb64_coin_seg3_dl_red_side[];
extern const Gfx mb64_coin_seg3_dl_red_tilt_left[];
extern const Gfx mb64_coin_seg3_dl_green_front[];
extern const Gfx mb64_coin_seg3_dl_green_tilt_right[];
extern const Gfx mb64_coin_seg3_dl_green_side[];
extern const Gfx mb64_coin_seg3_dl_green_tilt_left[];
extern const GeoLayout mb64_maker_toad_geo[];
extern const GeoLayout mb64_maker_penguin_geo[];
extern const GeoLayout mb64_maker_ukiki_geo[];
extern const Gfx mb64_maker_toad_seg6_dl_06007300[];
extern const Gfx mb64_maker_toad_seg6_dl_06007498[];
extern const Gfx mb64_maker_toad_seg6_dl_060076C0[];
extern const Gfx mb64_maker_toad_seg6_dl_06007710[];
extern const Gfx mb64_maker_toad_seg6_us_dl_06007788[];
extern const Gfx mb64_maker_toad_seg6_dl_06007960[];
extern const Gfx mb64_maker_toad_seg6_dl_06007A48[];
extern const Gfx mb64_maker_toad_seg6_us_dl_06007B00[];
extern const Gfx mb64_maker_toad_seg6_dl_06007D10[];
extern const Gfx mb64_maker_toad_seg6_dl_06007EB0[];
extern const Gfx mb64_maker_toad_seg6_dl_060080C0[];
extern const Gfx mb64_maker_toad_seg6_dl_060081F8[];
extern const Gfx mb64_maker_toad_seg6_dl_060083E8[];
extern const Gfx mb64_maker_toad_seg6_dl_06008520[];
extern const Gfx mb64_maker_toad_seg6_us_dl_06008608[];
extern const Gfx mb64_maker_toad_seg6_dl_06008748[];
extern const Gfx mb64_maker_toad_seg6_dl_06008890[];
extern const Gfx mb64_maker_toad_seg6_dl_06008A90[];
extern const Gfx mb64_maker_toad_seg6_dl_06008BD8[];
extern const Gfx mb64_maker_penguin_seg5_sub_dl_eyes_model[];
extern const Gfx mb64_maker_penguin_seg5_sub_dl_beak_model[];
extern const Gfx mb64_maker_penguin_seg5_sub_dl_head_model[];
extern const Gfx mb64_maker_penguin_seg5_sub_dl_head_begin[];
extern const Gfx mb64_maker_penguin_seg5_dl_head[];
extern const Gfx mb64_maker_penguin_seg5_dl_head_eyes_open[];
extern const Gfx mb64_maker_penguin_seg5_dl_head_eyes_half_closed[];
extern const Gfx mb64_maker_penguin_seg5_dl_head_eyes_closed[];
extern const Gfx mb64_maker_penguin_seg5_dl_head_eyes_angry[];
extern const Gfx mb64_maker_penguin_seg5_dl_head_eyes_sad[];
extern const Gfx mb64_maker_penguin_seg5_dl_05007198[];
extern const Gfx mb64_maker_penguin_seg5_dl_050071E8[];
extern const Gfx mb64_maker_penguin_seg5_dl_05007238[];
extern const Gfx mb64_maker_penguin_seg5_dl_050072C8[];
extern const Gfx mb64_maker_penguin_seg5_dl_05007358[];
extern const Gfx mb64_maker_penguin_seg5_dl_05007540[];
extern const Collision mb64_maker_penguin_seg5_collision_05008B88[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B040[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B1D8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B278[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B2B8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B2E8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B310[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B660[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B7E8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B820[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B920[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500B988[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BA90[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BB28[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BC10[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BC78[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BDA0[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BE38[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BF60[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500BFF8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C120[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C1B8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C2D0[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C368[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C490[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C528[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C650[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C6E8[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C800[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C898[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500C9B0[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500CA48[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500CF68[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500CFF0[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500D078[];
extern const Gfx mb64_maker_ukiki_seg5_dl_0500D108[];
extern const struct Animation *const mb64_maker_toad_seg6_anims_0600FB58[];
extern const struct Animation *const mb64_maker_penguin_seg5_anims_05008B74[];
extern const struct Animation *const mb64_maker_ukiki_seg5_anims_05015784[];

extern const Gfx vexclamation_box_seg8_dl_08019318[];
extern const Gfx vexclamation_box_seg8_dl_08019378[];
extern const Gfx vexclamation_box_seg8_dl_080193D8[];
extern const Gfx vexclamation_box_seg8_dl_08019438[];

#endif
