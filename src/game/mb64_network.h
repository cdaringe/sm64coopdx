#ifndef MB64_NETWORK_H
#define MB64_NETWORK_H

#include "types.h"

struct Object;

#define MB64_NETWORK_INITIAL_SYNC_ID_BASE 1024
#define MB64_NETWORK_INITIAL_SYNC_ID_LIMIT 2047

struct Mb64NetworkDiagnostics {
    u32 levelEpoch;
    u32 levelEpochChanges;
    u32 reservedRemovalIdsCleared;
    u32 staleObjectPacketsRejected;
    u32 staleAreaPacketsRejected;
    u32 initialObjectsAssigned;
    u32 initialObjectsFinalized;
    u32 initialObjectsRetiredBeforeFinalize;
    u32 behaviorSyncDefinitionsPreserved;
    u32 syncIdCollisions;
    u32 areaResyncRequests;
    u32 starPacketsApplied;
    u32 lastStarPacketMaskLo;
    u32 lastStarPacketMaskHi;
    s32 lastStarPacketCount;
    s32 lastStarPacketMarioStars;
    u32 coinPacketsApplied;
    u32 lastCoinPacketSyncId;
    u32 lastCoinPacketMatchedSyncId;
    s32 lastCoinPacketValue;
    u32 lastCoinPacketExactMatch;
};

void mb64_network_begin_level_epoch(u32 epoch);
u32 mb64_network_level_epoch(void);
bool mb64_network_accept_epoch(u32 epoch, bool areaPacket);
bool mb64_network_object_uses_epoch(const struct Object *obj);
void mb64_network_begin_initial_objects(void);
void mb64_network_end_initial_objects(void);
bool mb64_network_prepare_initial_object(struct Object *obj);
bool mb64_network_finalize_initial_object(struct Object *obj, s32 authoredType);
void mb64_network_retire_initial_object(u32 syncId);
bool mb64_network_is_local_authority(struct Object *obj);
void mb64_network_send_spawned_object(struct Object *obj, u32 model);
void mb64_network_note_host_synced_load(void);
void mb64_network_after_object_update(void);
void mb64_network_configure_ridable(struct Object *obj);
void mb64_network_send_state_event(struct Object *obj);
void mb64_network_note_star_packet_applied(u64 mask, s32 count, s32 marioStars);
void mb64_network_note_coin_packet_applied(
    u32 syncId,
    u32 matchedSyncId,
    s32 coinValue,
    bool exactMatch);
u32 mb64_network_initial_sync_id(u32 ordinal);
void mb64_network_get_diagnostics(struct Mb64NetworkDiagnostics *diag);

#endif
