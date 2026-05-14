#ifndef MB64_OBJECTS_H
#define MB64_OBJECTS_H

#include "mb64.h"

struct Object;

void mb64_objects_spawn(const mb64_level_t *lvl);
void mb64_objects_free(void);
int mb64_objects_is_spawned(const struct Object *obj);

#endif /* MB64_OBJECTS_H */
