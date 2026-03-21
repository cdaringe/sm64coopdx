#ifndef DEBUG_HUD_H
#define DEBUG_HUD_H

#include <PR/ultratypes.h>

/* --------------------------------------------------------------------------
 * MB64 debug HUD
 *
 * Provides an on-screen overlay showing:
 *   - mb64 level name and tile/object counts (populated by the mb64 loader)
 *   - Mario world-space position (x, y, z)
 *   - Mario action flags
 *   - Collision state: floor / wall / ceiling contact booleans
 *
 * The loader (libmb64 integration, scenario 6+) fills gMb64LevelName,
 * gMb64TileCount, and gMb64ObjectCount before the first frame renders.
 * Until then the defaults (empty name / zero counts) are displayed.
 *
 * Toggle with gMb64DebugHudEnabled (1 = shown, 0 = hidden).
 * -------------------------------------------------------------------------- */

#define MB64_LEVEL_NAME_MAX 64

/* Set by mb64 loader once a level is parsed. */
extern char  gMb64LevelName[MB64_LEVEL_NAME_MAX];
extern s32   gMb64TileCount;
extern s32   gMb64ObjectCount;

/* Runtime toggle: 1 = HUD visible, 0 = hidden. */
extern s32   gMb64DebugHudEnabled;

/* Called from area.c inside the DJUI displaylist block. */
void render_mb64_debug_hud(void);

#endif /* DEBUG_HUD_H */
