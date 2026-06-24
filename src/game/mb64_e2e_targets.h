#ifndef MB64_E2E_TARGETS_H
#define MB64_E2E_TARGETS_H

#include <stdbool.h>

#include "mb64.h"

bool mb64_e2e_target_is_big_chill_bully(const char *target);
const mb64_obj_t *mb64_e2e_targets_find_focus_object(const mb64_level_t *level,
                                                     const char *target);

#endif // MB64_E2E_TARGETS_H
