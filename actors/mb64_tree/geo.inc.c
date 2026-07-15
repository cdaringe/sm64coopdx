// 0x16000FE8
const GeoLayout mb64_bubbly_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
   #ifdef OBJ_OPACITY_BY_CAM_DIST
         GEO_ASM(GEO_TRANSPARENCY_MODE_INTER, geo_update_layer_transparency),
         GEO_SWITCH_CASE(2, geo_switch_anim_state),
         GEO_OPEN_NODE(),
   #endif
            GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_bubbly),
   #ifdef OBJ_OPACITY_BY_CAM_DIST
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT_INTER, mb64_tree_seg3_dl_bubbly_transparent),
         GEO_CLOSE_NODE(),
   #endif
      GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

// 0x16001000
const GeoLayout mb64_farm_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
         GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_spiky),
      GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

// 0x16001000
const GeoLayout mb64_spiky_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
#ifdef OBJ_OPACITY_BY_CAM_DIST
      GEO_ASM(GEO_TRANSPARENCY_MODE_INTER, geo_update_layer_transparency),
      GEO_SWITCH_CASE(2, geo_switch_anim_state),
      GEO_OPEN_NODE(),
#endif
         GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_spiky_real),
#ifdef OBJ_OPACITY_BY_CAM_DIST
         GEO_DISPLAY_LIST(LAYER_TRANSPARENT_INTER, mb64_tree_seg3_dl_spiky_transparent),
      GEO_CLOSE_NODE(),
#endif
   GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

// 0x16001018
const GeoLayout mb64_snow_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
#ifdef OBJ_OPACITY_BY_CAM_DIST
      GEO_ASM(GEO_TRANSPARENCY_MODE_INTER, geo_update_layer_transparency),
      GEO_SWITCH_CASE(2, geo_switch_anim_state),
      GEO_OPEN_NODE(),
#endif
         GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_snowy_pine),
#ifdef OBJ_OPACITY_BY_CAM_DIST
         GEO_DISPLAY_LIST(LAYER_TRANSPARENT_INTER, mb64_tree_seg3_dl_snowy_pine_transparent),
      GEO_CLOSE_NODE(),
#endif
   GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

// 0x16001048
const GeoLayout mb64_palm_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
#ifdef OBJ_OPACITY_BY_CAM_DIST
      GEO_ASM(GEO_TRANSPARENCY_MODE_INTER, geo_update_layer_transparency),
      GEO_SWITCH_CASE(2, geo_switch_anim_state),
      GEO_OPEN_NODE(),
#endif
         GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_palm),
#ifdef OBJ_OPACITY_BY_CAM_DIST
         GEO_DISPLAY_LIST(LAYER_TRANSPARENT_INTER, mb64_tree_seg3_dl_palm_transparent),
      GEO_CLOSE_NODE(),
#endif
   GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

const GeoLayout mb64_dead_tree_geo[] = {
   GEO_CULLING_RADIUS(800),
   GEO_OPEN_NODE(),
      GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0x88, 300),
      GEO_OPEN_NODE(),
   #ifdef OBJ_OPACITY_BY_CAM_DIST
         GEO_ASM(GEO_TRANSPARENCY_MODE_INTER, geo_update_layer_transparency),
         GEO_SWITCH_CASE(2, geo_switch_anim_state),
         GEO_OPEN_NODE(),
   #endif
            GEO_DISPLAY_LIST(LAYER_ALPHA, mb64_tree_seg3_dl_dead),
   #ifdef OBJ_OPACITY_BY_CAM_DIST
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT_INTER, mb64_tree_seg3_dl_bubbly_transparent),
         GEO_CLOSE_NODE(),
   #endif
      GEO_CLOSE_NODE(),
   GEO_CLOSE_NODE(),
   GEO_END(),
};
