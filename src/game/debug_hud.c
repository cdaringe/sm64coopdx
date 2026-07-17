/*
 * MB64 debug HUD state.
 *
 * Text rendering is deliberately owned by mods/mb64-loader's declarative
 * Martian Mono overlay. Keeping this hook inert prevents E2E labels, loader
 * status, and collision diagnostics from falling back to independent white
 * DJUI panels when only one overlay section is enabled.
 */

#include <PR/ultratypes.h>

#include "debug_hud.h"

char gMb64LevelName[MB64_LEVEL_NAME_MAX] = "";
s32 gMb64TileCount = 0;
s32 gMb64ObjectCount = 0;
s32 gMb64DebugHudEnabled = 0;

void render_mb64_debug_hud(void) {
    /* Rendered by the MB64 loader's single declarative overlay path. */
}
