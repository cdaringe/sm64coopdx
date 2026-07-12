#include <string.h>

#include "sm64.h"
#include "behavior_table.h"
#include "object_fields.h"
#include "object_list_processor.h"
#include "mb64_object_types.h"
#include "mb64_integration.h"
#include "mb64_network.h"
#include "pc/network/network.h"
#include "pc/network/packets/packet.h"
#include "pc/network/sync_object.h"
#include "pc/debuglog.h"

#define MB64_NETWORK_SYNC_DISTANCE 12000.0f
#define MB64_NETWORK_INITIAL_CAPACITY \
    (MB64_NETWORK_INITIAL_SYNC_ID_LIMIT - MB64_NETWORK_INITIAL_SYNC_ID_BASE + 1)

static bool sAssigningInitialObjects;
static bool sPendingAreaResync;
static u32 sLevelEpoch;
static bool sFinalizedInitialObjects[MB64_NETWORK_INITIAL_CAPACITY];
static bool sRetiredInitialObjects[MB64_NETWORK_INITIAL_CAPACITY];
static u32 sNextInitialOrdinal;
static struct Mb64NetworkDiagnostics sDiagnostics;

void mb64_network_begin_level_epoch(u32 epoch) {
    if (epoch == 0 || epoch == sLevelEpoch) {
        return;
    }
    sLevelEpoch = epoch;
    sDiagnostics.levelEpoch = epoch;
    sDiagnostics.levelEpochChanges++;
    sDiagnostics.reservedRemovalIdsCleared += area_remove_sync_ids_remove_range(
        MB64_NETWORK_INITIAL_SYNC_ID_BASE,
        MB64_NETWORK_INITIAL_SYNC_ID_LIMIT);
}

u32 mb64_network_level_epoch(void) {
    return mb64_integration_is_active() ? sLevelEpoch : 0;
}

bool mb64_network_accept_epoch(u32 epoch, bool areaPacket) {
    if (epoch == mb64_network_level_epoch()) {
        return true;
    }
    if (areaPacket) {
        sDiagnostics.staleAreaPacketsRejected++;
    } else {
        sDiagnostics.staleObjectPacketsRejected++;
    }
    return false;
}

bool mb64_network_object_uses_epoch(const struct Object *obj) {
    return mb64_integration_is_active() && obj != NULL &&
        obj->oSyncID >= MB64_NETWORK_INITIAL_SYNC_ID_BASE &&
        obj->oSyncID <= MB64_NETWORK_INITIAL_SYNC_ID_LIMIT;
}

u32 mb64_network_initial_sync_id(u32 ordinal) {
    if (ordinal >= MB64_NETWORK_INITIAL_CAPACITY) {
        return 0;
    }
    return MB64_NETWORK_INITIAL_SYNC_ID_BASE + ordinal;
}

void mb64_network_begin_initial_objects(void) {
    const u32 levelEpoch = sDiagnostics.levelEpoch;
    const u32 levelEpochChanges = sDiagnostics.levelEpochChanges;
    const u32 reservedRemovalIdsCleared = sDiagnostics.reservedRemovalIdsCleared;
    const u32 staleObjectPacketsRejected = sDiagnostics.staleObjectPacketsRejected;
    const u32 staleAreaPacketsRejected = sDiagnostics.staleAreaPacketsRejected;
    const u32 areaResyncRequests = sDiagnostics.areaResyncRequests;
    const u32 starPacketsApplied = sDiagnostics.starPacketsApplied;
    const u32 lastStarPacketMaskLo = sDiagnostics.lastStarPacketMaskLo;
    const u32 lastStarPacketMaskHi = sDiagnostics.lastStarPacketMaskHi;
    const s32 lastStarPacketCount = sDiagnostics.lastStarPacketCount;
    const s32 lastStarPacketMarioStars = sDiagnostics.lastStarPacketMarioStars;
    const u32 coinPacketsApplied = sDiagnostics.coinPacketsApplied;
    const u32 lastCoinPacketSyncId = sDiagnostics.lastCoinPacketSyncId;
    const u32 lastCoinPacketMatchedSyncId = sDiagnostics.lastCoinPacketMatchedSyncId;
    const s32 lastCoinPacketValue = sDiagnostics.lastCoinPacketValue;
    const u32 lastCoinPacketExactMatch = sDiagnostics.lastCoinPacketExactMatch;

    memset(&sDiagnostics, 0, sizeof(sDiagnostics));
    sDiagnostics.levelEpoch = levelEpoch;
    sDiagnostics.levelEpochChanges = levelEpochChanges;
    sDiagnostics.reservedRemovalIdsCleared = reservedRemovalIdsCleared;
    sDiagnostics.staleObjectPacketsRejected = staleObjectPacketsRejected;
    sDiagnostics.staleAreaPacketsRejected = staleAreaPacketsRejected;
    sDiagnostics.areaResyncRequests = areaResyncRequests;
    sDiagnostics.starPacketsApplied = starPacketsApplied;
    sDiagnostics.lastStarPacketMaskLo = lastStarPacketMaskLo;
    sDiagnostics.lastStarPacketMaskHi = lastStarPacketMaskHi;
    sDiagnostics.lastStarPacketCount = lastStarPacketCount;
    sDiagnostics.lastStarPacketMarioStars = lastStarPacketMarioStars;
    sDiagnostics.coinPacketsApplied = coinPacketsApplied;
    sDiagnostics.lastCoinPacketSyncId = lastCoinPacketSyncId;
    sDiagnostics.lastCoinPacketMatchedSyncId = lastCoinPacketMatchedSyncId;
    sDiagnostics.lastCoinPacketValue = lastCoinPacketValue;
    sDiagnostics.lastCoinPacketExactMatch = lastCoinPacketExactMatch;
    memset(sFinalizedInitialObjects, 0, sizeof(sFinalizedInitialObjects));
    memset(sRetiredInitialObjects, 0, sizeof(sRetiredInitialObjects));
    sNextInitialOrdinal = 0;
    sAssigningInitialObjects = true;
}

void mb64_network_end_initial_objects(void) {
    sAssigningInitialObjects = false;
}

bool mb64_network_prepare_initial_object(struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    obj->oSyncDeath = 0;
    if (!sAssigningInitialObjects) {
        return false;
    }
    if ((obj->coopFlags & COOP_OBJ_FLAG_NON_SYNC) != 0) {
        return false;
    }
    if (obj->oSyncID >= MB64_NETWORK_INITIAL_SYNC_ID_BASE &&
        obj->oSyncID <= MB64_NETWORK_INITIAL_SYNC_ID_LIMIT) {
        return true;
    }

    const u32 syncId = mb64_network_initial_sync_id(sNextInitialOrdinal++);
    if (syncId == 0) {
        return false;
    }
    if (!sync_object_rebind_id(obj, syncId)) {
        struct SyncObject *owner = sync_object_get(syncId);
        LOG_ERROR(
            "MB64 deterministic sync id collision id=%u new_behavior=%d owner_behavior=%d owner_active=%d",
            syncId,
            get_id_from_behavior(obj->behavior),
            owner != NULL && owner->o != NULL ? (s32)get_id_from_behavior(owner->o->behavior) : -1,
            owner != NULL && owner->o != NULL ? owner->o->activeFlags : 0);
        sDiagnostics.syncIdCollisions++;
        return false;
    }
    sDiagnostics.initialObjectsAssigned++;
    return true;
}

static void mb64_network_add_field(struct Object *obj, void *field, u8 sizeBytes) {
    struct SyncObject *so = obj != NULL ? sync_object_get(obj->oSyncID) : NULL;
    if (so == NULL || field == NULL) {
        return;
    }
    for (u32 i = 0; i < so->extraFieldCount; i++) {
        if (so->extraFields[i] == field) {
            return;
        }
    }
    sync_object_init_field_with_size(obj, field, sizeBytes);
}

#define MB64_NETWORK_ADD_FIELD(obj, field) \
    mb64_network_add_field((obj), &(field), sizeof(field))

static void mb64_network_add_common_fields(
    struct Object *obj,
    const mb64_object_network_descriptor_t *descriptor
) {
    if (obj == NULL || descriptor == NULL) {
        return;
    }
    if (descriptor->common_fields & MB64_OBJECT_NETWORK_FIELD_VISUAL) {
        MB64_NETWORK_ADD_FIELD(obj, obj->oAnimState);
        MB64_NETWORK_ADD_FIELD(obj, obj->oOpacity);
    }
    if (descriptor->common_fields & MB64_OBJECT_NETWORK_FIELD_ORIENTATION) {
        MB64_NETWORK_ADD_FIELD(obj, obj->oMoveAnglePitch);
        MB64_NETWORK_ADD_FIELD(obj, obj->oMoveAngleRoll);
        MB64_NETWORK_ADD_FIELD(obj, obj->oFaceAnglePitch);
        MB64_NETWORK_ADD_FIELD(obj, obj->oFaceAngleYaw);
        MB64_NETWORK_ADD_FIELD(obj, obj->oFaceAngleRoll);
    }
    if (descriptor->common_fields & MB64_OBJECT_NETWORK_FIELD_MOVE_FLAGS) {
        MB64_NETWORK_ADD_FIELD(obj, obj->oMoveFlags);
    }
    if (descriptor->common_fields & MB64_OBJECT_NETWORK_FIELD_HEALTH) {
        MB64_NETWORK_ADD_FIELD(obj, obj->oHealth);
    }
}

static const mb64_object_network_descriptor_t *mb64_network_descriptor(s32 authoredType) {
    static const mb64_object_network_descriptor_t generated = {
        MB64_OBJECT_NETWORK_CONTINUOUS,
        MB64_OBJECT_NETWORK_FIELD_VISUAL |
            MB64_OBJECT_NETWORK_FIELD_ORIENTATION |
            MB64_OBJECT_NETWORK_FIELD_MOVE_FLAGS |
            MB64_OBJECT_NETWORK_FIELD_HEALTH,
        MB64_OBJECT_NETWORK_CHILDREN_NONE, 1, 1,
    };
    if (authoredType < 0 || authoredType >= MB64_OBJECT_TYPE_COUNT) {
        return &generated;
    }
    return mb64_object_network_descriptor_for_type((u8)authoredType);
}

bool mb64_network_finalize_initial_object(struct Object *obj, s32 authoredType) {
    if (obj == NULL || obj->oSyncID < MB64_NETWORK_INITIAL_SYNC_ID_BASE ||
        obj->oSyncID > MB64_NETWORK_INITIAL_SYNC_ID_LIMIT) {
        return false;
    }
    const u32 ordinal = obj->oSyncID - MB64_NETWORK_INITIAL_SYNC_ID_BASE;
    if (sFinalizedInitialObjects[ordinal]) {
        return true;
    }

    const bool behaviorInitialized = sync_object_is_initialized(obj->oSyncID);
    struct SyncObject *so = sync_object_init(obj, MB64_NETWORK_SYNC_DISTANCE);
    if (so == NULL) {
        return false;
    }
    if (behaviorInitialized) {
        sDiagnostics.behaviorSyncDefinitionsPreserved++;
    }
    so->syncDeathEvent = true;
    mb64_network_add_common_fields(obj, mb64_network_descriptor(authoredType));
    sFinalizedInitialObjects[ordinal] = true;
    sDiagnostics.initialObjectsFinalized++;
    return true;
}

void mb64_network_retire_initial_object(u32 syncId) {
    if (syncId < MB64_NETWORK_INITIAL_SYNC_ID_BASE ||
        syncId > MB64_NETWORK_INITIAL_SYNC_ID_LIMIT) {
        return;
    }
    const u32 ordinal = syncId - MB64_NETWORK_INITIAL_SYNC_ID_BASE;
    if (sFinalizedInitialObjects[ordinal] || sRetiredInitialObjects[ordinal]) {
        return;
    }
    sRetiredInitialObjects[ordinal] = true;
    sDiagnostics.initialObjectsRetiredBeforeFinalize++;
}

bool mb64_network_is_local_authority(struct Object *obj) {
    if (obj == NULL) {
        return false;
    }
    return gNetworkType == NT_NONE || sync_object_is_owned_locally(obj->oSyncID);
}

void mb64_network_send_spawned_object(struct Object *obj, u32 model) {
    if (obj == NULL || gNetworkType == NT_NONE) {
        return;
    }
    if (!sync_object_set_id(obj) || obj->oSyncID == 0) {
        return;
    }
    network_send_spawn_objects(&obj, &model, 1);
}

void mb64_network_note_host_synced_load(void) {
    if (gNetworkType == NT_CLIENT) {
        sPendingAreaResync = true;
    }
}

void mb64_network_after_object_update(void) {
    if (!sPendingAreaResync || gNetworkType != NT_CLIENT ||
        gNetworkPlayerLocal == NULL || gNetworkPlayerServer == NULL ||
        !gNetworkPlayerLocal->currAreaSyncValid) {
        return;
    }
    sPendingAreaResync = false;
    network_send_area_request(gNetworkPlayerLocal, gNetworkPlayerServer);
    sDiagnostics.areaResyncRequests++;
}

void mb64_network_configure_ridable(struct Object *obj) {
    if (obj == NULL) {
        return;
    }
    struct SyncObject *so = sync_object_init(obj, MB64_NETWORK_SYNC_DISTANCE);
    if (so == NULL) {
        return;
    }
    if (so->maxSyncDistance >= 0.0f && so->maxSyncDistance < MB64_NETWORK_SYNC_DISTANCE) {
        so->maxSyncDistance = MB64_NETWORK_SYNC_DISTANCE;
    }
    MB64_NETWORK_ADD_FIELD(obj, obj->heldByPlayerIndex);
}

void mb64_network_send_state_event(struct Object *obj) {
    if (obj == NULL || obj->oSyncID == 0) {
        return;
    }
    network_send_object_reliability(obj, true);
}

void mb64_network_note_star_packet_applied(u64 mask, s32 count, s32 marioStars) {
    sDiagnostics.starPacketsApplied++;
    sDiagnostics.lastStarPacketMaskLo = (u32)(mask & 0xFFFFFFFFu);
    sDiagnostics.lastStarPacketMaskHi = (u32)(mask >> 32);
    sDiagnostics.lastStarPacketCount = count;
    sDiagnostics.lastStarPacketMarioStars = marioStars;
}

void mb64_network_note_coin_packet_applied(
    u32 syncId,
    u32 matchedSyncId,
    s32 coinValue,
    bool exactMatch
) {
    sDiagnostics.coinPacketsApplied++;
    sDiagnostics.lastCoinPacketSyncId = syncId;
    sDiagnostics.lastCoinPacketMatchedSyncId = matchedSyncId;
    sDiagnostics.lastCoinPacketValue = coinValue;
    sDiagnostics.lastCoinPacketExactMatch = exactMatch ? 1 : 0;
}

void mb64_network_get_diagnostics(struct Mb64NetworkDiagnostics *diag) {
    if (diag != NULL) {
        *diag = sDiagnostics;
    }
}
