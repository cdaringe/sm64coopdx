#ifndef MB64_OBJECTS_H
#define MB64_OBJECTS_H

#include "mb64.h"

struct Object;

struct Mb64ObjectNetworkDiagnostics {
    u32 active;
    u32 synced;
    u32 dynamic;
    u32 dynamicSynced;
    u32 bully;
    u32 bullySynced;
    u32 thwomp;
    u32 thwompSynced;
    u32 bulletBill;
    u32 bulletBillSynced;
};

void mb64_objects_spawn(const mb64_level_t *lvl);
void mb64_objects_free(void);
int mb64_objects_is_spawned(const struct Object *obj);
void mb64_objects_get_network_diagnostics(struct Mb64ObjectNetworkDiagnostics *diag);
struct Object *mb64_objects_find_nearest_pokey(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_pokey_part(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_bullet_bill(f32 x, f32 y, f32 z);
struct Object *mb64_objects_find_nearest_fire_piranha(f32 x, f32 y, f32 z);
void mb64_objects_prime_fire_piranha_for_e2e(f32 x, f32 y, f32 z);
struct Object *mb64_objects_stage_bullet_bill_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
struct Object *mb64_objects_stage_bullet_bill_comparison_for_e2e(f32 x, f32 y, f32 z, s16 yaw);
void mb64_objects_set_e2e_visibility(struct Object *visibleObject);
void mb64_objects_set_e2e_terrain_visibility(void);
void mb64_objects_restore_e2e_visibility(void);

#endif /* MB64_OBJECTS_H */
