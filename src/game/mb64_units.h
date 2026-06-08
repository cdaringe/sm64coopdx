#ifndef MB64_UNITS_H
#define MB64_UNITS_H

/*
 * MB64's authored grid uses TILE_SIZE 256 in Mario-Builder-64/src/mb64/main.h.
 * Keep CoopDx render, collision, object placement, and E2E probes on the same
 * conversion so authored gaps, cliffs, object positions, and visual geometry
 * cannot drift independently.
 */
#define MB64_TILE_SCALE 256
#define MB64_TILE_SCALE_F 256.0f
#define MB64_TILE_HALF_SCALE (MB64_TILE_SCALE / 2)
#define MB64_TILE_HALF_SCALE_F (MB64_TILE_SCALE_F * 0.5f)
#define MB64_TILE_SUBUNITS 16
#define MB64_GRID_CENTRE 32
#define MB64_GRID_SIZE 64

#endif
