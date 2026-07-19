#ifndef MB64_RENDER_H
#define MB64_RENDER_H

/**
 * mb64_render.h — Scenario 11: render mb64 level tiles as 3D geometry.
 *
 * Flow:
 *   1. mb64_render_build(lvl)   — builds static Vtx+Gfx buffers from tile data.
 *   2. mb64_render_on_level_init() — marks that a geo node needs to be
 *                                    injected into gCurrentArea on next frame.
 *   3. mb64_render_inject_geo() — called from render_game(); finds the
 *                                  GraphNodeMasterList in gCurrentArea and
 *                                  attaches a GraphNodeGenerated that calls
 *                                  geo_mb64_main() every frame.
 *   4. geo_mb64_main()          — returns the pre-built display list; the
 *                                  master-list system applies the camera matrix
 *                                  so vertices in world-space project correctly.
 *   5. mb64_render_free()       — releases heap buffers and resets state.
 */

#include "engine/graph_node.h"
#include "types.h"
#include "mb64.h"

/** 1 = display list is built and ready to render. */
extern int gMb64RenderReady;

/** Number of duplicate coplanar render faces found in the last built MB64 mesh. */
u32 mb64_render_last_duplicate_face_count(void);

/** Number of terrain faces emitted to each render layer by the last build. */
u32 mb64_render_last_opaque_face_count(void);
u32 mb64_render_last_transparent_face_count(void);
u32 mb64_render_animated_material_count(void);
u32 mb64_render_animated_material_prepare_count(void);
int mb64_render_animated_material_window_changed(void);
void mb64_render_set_e2e_animated_only(int enabled);

/** Build static Vtx+Gfx buffers from parsed level tiles.  Call after a
 *  successful mb64_integration_load().  Safe to call with NULL (no-op). */
void mb64_render_build(const mb64_level_t *lvl);

/** Release all heap buffers allocated by mb64_render_build(). */
void mb64_render_free(void);

/** Mark that the geo node must be (re-)injected on the next render pass.
 *  Call once per level init (after gCurrentArea is valid). */
void mb64_render_on_level_init(void);

/** Inject the GraphNodeGenerated into gCurrentArea's master-list subtree.
 *  Called from render_game() in area.c before geo_process_root(). */
void mb64_render_inject_geo(void);

/** Geo callback — registered on the GraphNodeGenerated node. */
Gfx *geo_mb64_main(s32 callContext, struct GraphNode *node, UNUSED void *mtxf);

#endif /* MB64_RENDER_H */
