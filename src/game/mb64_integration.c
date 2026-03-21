/**
 * mb64_integration.c — libmb64 linkage stub for sm64coopdx (scenario 9).
 *
 * References mb64_load/mb64_free so the linker pulls libmb64.a symbols into
 * the binary.  gMb64Level will be populated by the mod loader in scenario 10.
 */

#include "mb64.h"

/* Currently loaded level; NULL until scenario-10 mod loads an .mb64 file. */
mb64_level_t *gMb64Level = NULL;

/**
 * mb64_integration_load() — Load an .mb64 file and store the result.
 *
 * Frees any previously loaded level before loading the new one.
 * Returns 1 on success, 0 on failure.
 */
int mb64_integration_load(const char *path) {
    mb64_free(gMb64Level);
    gMb64Level = mb64_load(path);
    return (gMb64Level != NULL) ? 1 : 0;
}

/**
 * mb64_integration_free() — Release the currently loaded level.
 */
void mb64_integration_free(void) {
    mb64_free(gMb64Level);
    gMb64Level = NULL;
}
