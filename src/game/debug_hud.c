/*
 * debug_hud.c — MB64 on-screen debug overlay (scenario 5)
 *
 * Renders a semi-transparent text panel in the lower-left corner showing:
 *   Line 1: [MB64] tiles:<n> objs:<n>    <- mb64 parse results
 *   Line 2: name: <level name>
 *   Line 3: pos: X=<x> Y=<y> Z=<z>      <- Mario world position
 *   Line 4: action: <hex flags>          <- Mario action state
 *   Line 5: floor:<Y/N> wall:<Y/N> ceil:<Y/N>  <- collision contacts
 *
 * Must be called from inside a djui_gfx_displaylist_begin/end block.
 * Safe to call in headless builds (DJUI calls are no-ops with DUMMY renderer).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <PR/ultratypes.h>

#include "debug_hud.h"
#include "game/level_update.h"
#include "pc/djui/djui_hud_utils.h"
#include "pc/djui/djui.h"
#include "types.h"

/* ---------- globals (filled by mb64 loader in later scenarios) ---------- */

char  gMb64LevelName[MB64_LEVEL_NAME_MAX] = "";
s32   gMb64TileCount    = 0;
s32   gMb64ObjectCount  = 0;
s32   gMb64DebugHudEnabled = 1;

/* ----------------------------------------------------------------------- */

/* HUD layout in N64 resolution (320x240) */
#define HUD_X        4.0f
#define HUD_Y_START  140.0f
#define HUD_LINE_H   12.0f
#define HUD_SCALE    0.6f
#define HUD_STAMP_Y  224.0f

/* Emit a single line of text at (HUD_X, y) and advance y by HUD_LINE_H. */
static void hud_print_line(const char *msg, f32 *y) {
    djui_hud_print_text(msg, HUD_X, *y, HUD_SCALE);
    *y += HUD_LINE_H;
}

static void render_mb64_e2e_stamp(void) {
    const char *stamp = getenv("MB64_E2E_BUILD_ID");
    if (stamp == NULL || stamp[0] == '\0' || gDjuiInMainMenu) { return; }

    djui_hud_set_resolution(RESOLUTION_N64);
    djui_hud_set_font(FONT_NORMAL);
    djui_hud_set_color(255, 255, 255, 190);
    djui_hud_print_text(stamp, HUD_X, HUD_STAMP_Y, 0.32f);
}

void render_mb64_debug_hud(void) {
    render_mb64_e2e_stamp();

    const char *envEnabled = getenv("MB64_DEBUG_HUD");
    if (envEnabled != NULL && strcmp(envEnabled, "0") == 0) { return; }
    if (!gMb64DebugHudEnabled) { return; }
    if (gDjuiInMainMenu)        { return; }

    struct MarioState *m = &gMarioStates[0];

    /* Save caller's HUD params so we don't clobber them. */
    djui_hud_set_resolution(RESOLUTION_N64);
    djui_hud_set_font(FONT_HUD);

    /* Yellow text with slight transparency for readability. */
    djui_hud_set_color(255, 220, 0, 210);

    char buf[128];
    f32 y = HUD_Y_START;

    /* Line 1: mb64 tile/object counts */
    snprintf(buf, sizeof(buf), "[MB64] tiles:%d objs:%d",
             gMb64TileCount, gMb64ObjectCount);
    hud_print_line(buf, &y);

    /* Line 2: mb64 level name (blank until loader runs) */
    if (gMb64LevelName[0] != '\0') {
        snprintf(buf, sizeof(buf), "name: %.50s", gMb64LevelName);
    } else {
        snprintf(buf, sizeof(buf), "name: (none)");
    }
    hud_print_line(buf, &y);

    /* Line 3: Mario XYZ position */
    snprintf(buf, sizeof(buf), "pos: X=%.0f Y=%.0f Z=%.0f",
             (double)m->pos[0], (double)m->pos[1], (double)m->pos[2]);
    hud_print_line(buf, &y);

    /* Line 4: Mario action flags */
    snprintf(buf, sizeof(buf), "action: %08X", (unsigned int)m->action);
    hud_print_line(buf, &y);

    /* Line 5: collision contacts */
    snprintf(buf, sizeof(buf), "floor:%s wall:%s ceil:%s",
             m->floor ? "Y" : "N",
             m->wall  ? "Y" : "N",
             m->ceil  ? "Y" : "N");
    hud_print_line(buf, &y);

    /* Restore neutral colour for subsequent DJUI draws. */
    djui_hud_reset_color();
}
