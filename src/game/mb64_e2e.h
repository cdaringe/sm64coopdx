#ifndef MB64_E2E_H
#define MB64_E2E_H

#include <stdbool.h>

void mb64_e2e_write_state(void);
void mb64_e2e_before_area_update(void);
void mb64_e2e_after_area_update(void);
void mb64_e2e_update_camera(void);
void mb64_e2e_on_level_init(void);
bool mb64_e2e_holding_death_bubble_probe(void);

#endif // MB64_E2E_H
