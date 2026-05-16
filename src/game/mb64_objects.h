#ifndef MB64_OBJECTS_H
#define MB64_OBJECTS_H

#include "mb64.h"

struct Object;

void mb64_objects_spawn(const mb64_level_t *lvl);
void mb64_objects_free(void);
int mb64_objects_is_spawned(const struct Object *obj);
struct Object *mb64_objects_find_nearest_pokey(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_pokey_part(f32 x, f32 y, f32 z);

#endif /* MB64_OBJECTS_H */
