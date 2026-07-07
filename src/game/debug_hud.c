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
#include "game/mb64_integration.h"
#include "game/level_update.h"
#include "pc/djui/djui_fps_display.h"
#include "pc/djui/djui_hud_utils.h"
#include "pc/djui/djui.h"
#include "types.h"

/* ---------- globals (filled by mb64 loader in later scenarios) ---------- */

char  gMb64LevelName[MB64_LEVEL_NAME_MAX] = "";
s32   gMb64TileCount    = 0;
s32   gMb64ObjectCount  = 0;
s32   gMb64DebugHudEnabled = 0;

/* ----------------------------------------------------------------------- */

/* HUD layout in N64 resolution (320x240) */
#define HUD_X        4.0f
#define HUD_Y_START  140.0f
#define HUD_LINE_H   9.0f
#define HUD_SCALE    0.34f
#define HUD_STAMP_Y  224.0f
#define HUD_TEST_Y   200.0f
#define HUD_TEST_LABEL_MAX 96
#define HUD_LABEL_SCALE 0.32f
#define HUD_STAMP_SCALE 0.26f
#define HUD_LABEL_BG_H 16.0f
#define HUD_STAMP_BG_H 14.0f
#define HUD_PANEL_PAD 3.0f
#define HUD_PERF_X 4.0f
#define HUD_PERF_Y_START 86.0f

/* Emit a single line of text at (HUD_X, y) and advance y by HUD_LINE_H. */
static f32 hud_measure_text_width(const char *msg, f32 scale) {
    f32 width = 0.0f;
    f32 height = 0.0f;
    djui_hud_measure_text(msg, &width, &height);
    return width * scale;
}

static void hud_print_line(const char *msg, f32 *y) {
    djui_hud_print_text(msg, HUD_X, *y, HUD_SCALE, HUD_SCALE);
    *y += HUD_LINE_H;
}

static void hud_measure_line(const char *msg, f32 *maxWidth) {
    f32 width = hud_measure_text_width(msg, HUD_SCALE);
    if (width > *maxWidth) {
        *maxWidth = width;
    }
}

static void hud_sanitize_label(char *dst, size_t dstSize, const char *src) {
    size_t out = 0;
    if (dstSize == 0) { return; }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    for (size_t i = 0; src[i] != '\0' && out + 1 < dstSize; i++) {
        char c = src[i];
        if (c >= 'a' && c <= 'z') {
            dst[out++] = (char)(c - 'a' + 'A');
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            dst[out++] = c;
        } else if (out > 0 && dst[out - 1] != ' ') {
            dst[out++] = ' ';
        }
    }
    while (out > 0 && dst[out - 1] == ' ') { out--; }
    dst[out] = '\0';
}

static bool mb64_env_flag_enabled(const char *name) {
    const char *value = getenv(name);
    return value != NULL && value[0] != '\0' && strcmp(value, "0") != 0;
}

static bool mb64_compact_overlay_enabled(void) {
    return mb64_env_flag_enabled("MB64_DEBUG_COMPACT_OVERLAY") ||
        mb64_env_flag_enabled("MB64_DEBUG_OVERLAY");
}

static void render_mb64_perf_hud(void) {
    if (!mb64_env_flag_enabled("MB64_PERF_HUD")) { return; }
    if (gDjuiInMainMenu) { return; }

    struct Mb64IntegrationTiming timing;
    char lines[8][128];
    f32 y = HUD_PERF_Y_START;
    f32 maxWidth = 0.0f;
    mb64_integration_get_timing(&timing);

    snprintf(lines[0], sizeof(lines[0]), "[MB64 PERF] fps:%u frames:%u",
             (unsigned int)djui_fps_display_get_last_fps(),
             (unsigned int)timing.frameSamples);
    snprintf(lines[1], sizeof(lines[1]), "load:%ums render:%ums col:%ums obj:%ums",
             timing.loadMs, timing.renderMs, timing.collisionMs, timing.objectsMs);
    snprintf(lines[2], sizeof(lines[2]), "active area:%ums", timing.activeAreaTotalMs);
    snprintf(lines[3], sizeof(lines[3]), "area update avg/max:%u/%uus",
             timing.areaUpdateUsAvg, timing.areaUpdateUsMax);
    snprintf(lines[4], sizeof(lines[4]), "obj visuals avg/max:%u/%uus",
             timing.objectVisualsUsAvg, timing.objectVisualsUsMax);
    snprintf(lines[5], sizeof(lines[5]), "e2e avg/max:%u/%uus",
             timing.e2eUsAvg, timing.e2eUsMax);
    snprintf(lines[6], sizeof(lines[6]), "render prep avg/max:%u/%uus",
             timing.renderPrepareUsAvg, timing.renderPrepareUsMax);
    snprintf(lines[7], sizeof(lines[7]), "render prep samples:%u",
             timing.renderPrepareSamples);

    djui_hud_set_resolution(RESOLUTION_N64);
    djui_hud_set_font(FONT_NORMAL);
    for (u32 i = 0; i < 8; i++) {
        hud_measure_line(lines[i], &maxWidth);
    }
    djui_hud_set_color(255, 255, 255, 235);
    djui_hud_render_rect(
        HUD_PERF_X - HUD_PANEL_PAD,
        HUD_PERF_Y_START - HUD_PANEL_PAD,
        maxWidth + HUD_PANEL_PAD * 2.0f,
        HUD_LINE_H * 8.0f + HUD_PANEL_PAD * 2.0f);

    djui_hud_set_color(0, 0, 0, 255);
    for (u32 i = 0; i < 8; i++) {
        djui_hud_print_text(lines[i], HUD_PERF_X, y, HUD_SCALE, HUD_SCALE);
        y += HUD_LINE_H;
    }
    djui_hud_reset_color();
}

static void render_mb64_e2e_stamp(void) {
    const char *stamp = getenv("MB64_E2E_BUILD_ID");
    const char *focusEnabled = getenv("MB64_E2E_FOCUS_OBJECTS");
    const char *focusTarget = getenv("MB64_E2E_FOCUS_TARGET");
    const char *focusFile = getenv("MB64_E2E_FOCUS_FILE");
    const char *testLabelFile = getenv("MB64_E2E_TEST_LABEL_FILE");
    char fileTarget[32] = { 0 };
    char testLabel[HUD_TEST_LABEL_MAX] = { 0 };
    char displayLabel[HUD_TEST_LABEL_MAX] = { 0 };
    char displayStamp[HUD_TEST_LABEL_MAX] = { 0 };
    bool focusActive = focusEnabled != NULL && focusEnabled[0] != '\0' && focusEnabled[0] != '0';
    if (testLabelFile != NULL && testLabelFile[0] != '\0') {
        FILE *fp = fopen(testLabelFile, "r");
        if (fp != NULL) {
            if (fgets(testLabel, sizeof(testLabel), fp) != NULL) {
                testLabel[strcspn(testLabel, "\r\n")] = '\0';
            }
            fclose(fp);
        }
    }
    if (!focusActive && focusFile != NULL && focusFile[0] != '\0') {
        FILE *fp = fopen(focusFile, "r");
        if (fp != NULL) {
            if (fgets(fileTarget, sizeof(fileTarget), fp) != NULL) {
                fileTarget[strcspn(fileTarget, "\r\n\t ")] = '\0';
                focusActive = fileTarget[0] != '\0';
            }
            fclose(fp);
        }
    }
    if (((stamp == NULL || stamp[0] == '\0') && !focusActive && testLabel[0] == '\0') || gDjuiInMainMenu) { return; }

    djui_hud_set_resolution(RESOLUTION_N64);
    djui_hud_set_font(FONT_NORMAL);
    char label[HUD_TEST_LABEL_MAX] = { 0 };
    if (testLabel[0] != '\0' || focusActive) {
        if (testLabel[0] != '\0') {
            snprintf(label, sizeof(label), "%s", testLabel);
        } else {
            const char *target = fileTarget[0] != '\0' ? fileTarget : focusTarget;
            snprintf(label, sizeof(label), "TEST:%s", target != NULL && target[0] != '\0' ? target : "focus");
        }
    }
    if (label[0] != '\0') {
        hud_sanitize_label(displayLabel, sizeof(displayLabel), label);
        f32 width = hud_measure_text_width(displayLabel, HUD_LABEL_SCALE) + 10.0f;
        djui_hud_set_color(255, 255, 255, 235);
        djui_hud_render_rect(HUD_X - 2.0f, HUD_TEST_Y - 3.0f, width, HUD_LABEL_BG_H);
        djui_hud_set_color(0, 0, 0, 255);
        djui_hud_print_text(displayLabel, HUD_X, HUD_TEST_Y, HUD_LABEL_SCALE, HUD_LABEL_SCALE);
    }
    if (stamp != NULL && stamp[0] != '\0') {
        hud_sanitize_label(displayStamp, sizeof(displayStamp), stamp);
        f32 width = hud_measure_text_width(displayStamp, HUD_STAMP_SCALE) + 10.0f;
        djui_hud_set_color(255, 255, 255, 235);
        djui_hud_render_rect(HUD_X - 2.0f, HUD_STAMP_Y - 3.0f, width, HUD_STAMP_BG_H);
        djui_hud_set_color(0, 0, 0, 255);
        djui_hud_print_text(displayStamp, HUD_X, HUD_STAMP_Y, HUD_STAMP_SCALE, HUD_STAMP_SCALE);
    }
}

void render_mb64_debug_hud(void) {
    if (mb64_integration_should_suppress_debug_hud()) { return; }

    if (mb64_compact_overlay_enabled()) {
        render_mb64_perf_hud();
        return;
    }

    render_mb64_e2e_stamp();
    render_mb64_perf_hud();

    const char *envEnabled = getenv("MB64_DEBUG_HUD");
    const bool e2eEnabled = getenv("MB64_E2E_BUILD_ID") != NULL
        || getenv("MB64_E2E_TEST_LABEL_FILE") != NULL
        || getenv("MB64_E2E_FOCUS_OBJECTS") != NULL
        || getenv("MB64_E2E_STATE_FILE") != NULL;
    if (envEnabled != NULL && strcmp(envEnabled, "0") != 0) {
        gMb64DebugHudEnabled = 1;
    }
    if (e2eEnabled) {
        gMb64DebugHudEnabled = 1;
    }
    if (!gMb64DebugHudEnabled) { return; }
    if (gDjuiInMainMenu)        { return; }

    struct MarioState *m = &gMarioStates[0];

    /* Save caller's HUD params so we don't clobber them. */
    djui_hud_set_resolution(RESOLUTION_N64);
    djui_hud_set_font(FONT_NORMAL);

    char lines[5][128];
    f32 y = HUD_Y_START;
    f32 maxWidth = 0.0f;

    /* Line 1: mb64 tile/object counts */
    snprintf(lines[0], sizeof(lines[0]), "[MB64] tiles:%d objs:%d",
             gMb64TileCount, gMb64ObjectCount);

    /* Line 2: mb64 level name (blank until loader runs) */
    if (gMb64LevelName[0] != '\0') {
        snprintf(lines[1], sizeof(lines[1]), "name: %.50s", gMb64LevelName);
    } else {
        snprintf(lines[1], sizeof(lines[1]), "name: (none)");
    }

    /* Line 3: Mario XYZ position */
    snprintf(lines[2], sizeof(lines[2]), "pos: X=%.0f Y=%.0f Z=%.0f",
             (double)m->pos[0], (double)m->pos[1], (double)m->pos[2]);

    /* Line 4: Mario action flags */
    snprintf(lines[3], sizeof(lines[3]), "action: %08X", (unsigned int)m->action);

    /* Line 5: collision contacts */
    snprintf(lines[4], sizeof(lines[4]), "floor:%s wall:%s ceil:%s",
             m->floor ? "Y" : "N",
             m->wall  ? "Y" : "N",
             m->ceil  ? "Y" : "N");

    for (u32 i = 0; i < 5; i++) {
        hud_measure_line(lines[i], &maxWidth);
    }
    djui_hud_set_color(255, 255, 255, 235);
    djui_hud_render_rect(
        HUD_X - HUD_PANEL_PAD,
        HUD_Y_START - HUD_PANEL_PAD,
        maxWidth + HUD_PANEL_PAD * 2.0f,
        HUD_LINE_H * 5.0f + HUD_PANEL_PAD * 2.0f);

    djui_hud_set_color(0, 0, 0, 255);
    for (u32 i = 0; i < 5; i++) {
        hud_print_line(lines[i], &y);
    }

    /* Restore neutral colour for subsequent DJUI draws. */
    djui_hud_reset_color();
}
