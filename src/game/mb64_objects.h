#ifndef MB64_OBJECTS_H
#define MB64_OBJECTS_H

#include "mb64.h"

struct Object;

void mb64_objects_spawn(const mb64_level_t *lvl);
void mb64_objects_free(void);
int mb64_objects_is_spawned(const struct Object *obj);
struct Object *mb64_objects_find_nearest_pokey(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_pokey_part(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_bullet_bill(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_fire_piranha(f32 x, f32 y, f32 z);
void mb64_objects_prime_fire_piranha_for_e2e(f32 x, f32 y, f32 z);
struct Object *mb64_objects_stage_bullet_bill_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_bullet_bill_comparison_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
void mb64_objects_set_e2e_visibility(struct Object *visibleObject);
void mb64_objects_restore_e2e_visibility(void);

#endif /* MB64_OBJECTS_H */
