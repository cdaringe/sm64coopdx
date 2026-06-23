/**
 * envfx.h - Shared environment-effect mode ids.
 *
 * The particle implementations live in envfx_snow.c and envfx_bubbles.c, but
 * these ids are shared by level scripts, Lua override plumbing, network reset
 * code, and MB64 theme integration. Non-snow modes belong here instead of in
 * the snow renderer header.
 */

#ifndef ENVFX_H
#define ENVFX_H

#define ENVFX_MODE_NONE     0  /* no effects */
#define ENVFX_SNOW_NORMAL   1  /* CCM, SL */
#define ENVFX_SNOW_WATER    2  /* Secret Aquarium, Sunken Ship */
#define ENVFX_SNOW_BLIZZARD 3  /* unused */
#define ENVFX_ASHES         4  /* MB64 ashes rendered by weather particles */
#define ENVFX_SANDSTORM     5  /* MB64 sandstorm rendered by weather particles */
#define ENVFX_RAIN          6  /* MB64 rain rendered by weather particles */
#define ENVFX_MB64_SNOW     7  /* MB64 snow uses MB64 particle counts without changing vanilla snow */

#define ENVFX_BUBBLE_START      10 /* separates weather and bubble effects */

#define ENVFX_FLOWERS           11 /* unused */
#define ENVFX_LAVA_BUBBLES      12 /* LLL, BitFS, Bowser 2 */
#define ENVFX_WHIRLPOOL_BUBBLES 13 /* DDD */
#define ENVFX_JETSTREAM_BUBBLES 14 /* JRB, DDD submarine area */

#define ENVFX_MODE_NO_OVERRIDE -1 /* used for set_override_envfx() */

#endif
