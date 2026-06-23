#include "smlua.h"
#include "smlua_cobject.h"

#include <PR/gbi.h>
#include <dirent.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game/mb64_integration.h"
#include "game/mb64_collision.h"
#include "game/mb64_e2e.h"
#include "game/level_update.h"
#include "game/area.h"
#include "game/mario.h"
#include "game/mario_step.h"
#include "game/mario_actions_stationary.h"
#include "audio/external.h"
#include "engine/surface_collision.h"
#include "object_fields.h"
#include "level_commands.h"
#include "engine/math_util.h"
#include "engine/level_script.h"
#include "pc/djui/djui_hud_utils.h"
#include "pc/djui/djui_panel.h"
#include "pc/djui/djui_panel_mod_menu.h"
#include "pc/mods/mod.h"
#include "pc/mods/mods_utils.h"
#include "pc/platform.h"
#include "pc/network/network.h"
#include "pc/fs/fs.h"
#include "pc/utils/misc.h"
#include "include/level_misc_macros.h"
#include "include/macro_presets.h"
#include "utils/smlua_anim_utils.h"
#include "utils/smlua_collision_utils.h"
#include "game/hardcoded.h"
#include "include/macros.h"
#include "mb64_tile_types.h"

bool smlua_functions_valid_param_count(lua_State* L, int expected) {
    int top = lua_gettop(L);
    if (top != expected) {
        LOG_LUA_LINE("Improper param count: Expected %u, Received %u", expected, top);
        return false;
    }
    return true;
}

bool smlua_functions_valid_param_range(lua_State* L, int min, int max) {
    int top = lua_gettop(L);
    if (top < min || top > max) {
        LOG_LUA_LINE("Improper param count: Expected (%u - %u), Received %u", min, max, top);
        return false;
    }
    return true;
}

  ///////////
 // table //
///////////

int smlua_func_table_copy(lua_State *L) {
    LUA_STACK_CHECK_BEGIN_NUM(L, 1);

    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    if (lua_type(L, 1) != LUA_TTABLE) {
        LOG_LUA_LINE("table_copy() called with an invalid type for param 1: %s", luaL_typename(L, 1));
        return 0;
    }

    // Create a new table that will be the copy
    lua_newtable(L);

    // Iterate through original table
    lua_pushnil(L); // first key
    while (lua_next(L, 1) != 0) {

        // Stack at the start of iteration is orig_table, new_table, key, value
        // At the end of iteration, we need the key on top of the stack
        // But settable also needs the key, so we manipulate the stack to become:
        // orig_table, new_table, key, key, value   (before settable)
        // orig_table, new_table, key               (after settable)
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_settable(L, 2);
    }

    LUA_STACK_CHECK_END(L);
    return 1;
}

static void table_deepcopy_table(lua_State *L, int idxTable, int idxCache);

static void table_deepcopy_value(lua_State *L, int idx, int idxCache) {
    idx = lua_absindex(L, idx);
    if (lua_type(L, idx) == LUA_TTABLE) {
        table_deepcopy_table(L, idx, idxCache);
    } else {
        lua_pushvalue(L, idx);
    }
}

static void table_deepcopy_table(lua_State *L, int idxTable, int idxCache) {
    idxTable = lua_absindex(L, idxTable);
    idxCache = lua_absindex(L, idxCache);

    // Check the cache to see if the table has already been copied
    lua_pushvalue(L, idxTable);
    lua_rawget(L, idxCache);
    if (!lua_isnil(L, -1)) {
        return;
    }
    lua_pop(L, 1);

    // Create a new table that will be the copy and add it to the cache
    lua_newtable(L);
    int idxNewTable = lua_gettop(L);
    lua_pushvalue(L, idxTable);
    lua_pushvalue(L, idxNewTable);
    lua_rawset(L, idxCache);

    // Iterate through original table
    lua_pushnil(L); // first key
    while (lua_next(L, idxTable) != 0) {
        int idxKey = lua_absindex(L, -2);
        int idxValue = lua_absindex(L, -1);

        // Copy key and value to new table
        table_deepcopy_value(L, idxKey, idxCache);
        table_deepcopy_value(L, idxValue, idxCache);
        lua_settable(L, idxNewTable);

        // Pop value to set key on top of the stack
        lua_pop(L, 1);
    }

    // Copy metatable
    if (lua_getmetatable(L, idxTable)) {
        table_deepcopy_value(L, -1, idxCache);
        lua_setmetatable(L, idxNewTable);
        lua_pop(L, 1);
    }
}

int smlua_func_table_deepcopy(lua_State *L) {
    LUA_STACK_CHECK_BEGIN_NUM(L, 1);

    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    if (lua_type(L, 1) != LUA_TTABLE) {
        LOG_LUA_LINE("table_deepcopy() called with an invalid type for param 1: %s", luaL_typename(L, 1));
        return 0;
    }

    // Cache to prevent copying the same table twice
    lua_newtable(L);
    int idxCache = lua_gettop(L);

    table_deepcopy_table(L, 1, idxCache);

    lua_remove(L, idxCache);

    LUA_STACK_CHECK_END(L);
    return 1;
}

  //////////
 // misc //
//////////

int smlua_func_init_mario_after_warp(lua_State* L) {
    if (network_player_connected_count() >= 2) {
        LOG_LUA_LINE("init_mario_after_warp() can only be used in singleplayer");
        return 0;
    }

    if(!smlua_functions_valid_param_count(L, 0)) { return 0; }

    extern void init_mario_after_warp(void);
    init_mario_after_warp();

    return 1;
}

int smlua_func_reset_level(lua_State* L) {
    if (network_player_connected_count() >= 2) {
        LOG_LUA_LINE("reset_level() can only be used in singleplayer");
        return 0;
    }

    if(!smlua_functions_valid_param_count(L, 0)) { return 0; }

    gChangeLevel = gCurrLevelNum;

    return 1;
}

int smlua_func_network_init_object(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 3)) { return 0; }

    struct Object* obj = smlua_to_cobject(L, 1, LOT_OBJECT);
    if (!gSmLuaConvertSuccess || obj == NULL) { LOG_LUA("network_init_object: Failed to convert parameter 1"); return 0; }

    bool standardSync = smlua_to_boolean(L, 2);
    if (!gSmLuaConvertSuccess) { LOG_LUA("network_init_object: Failed to convert parameter 2"); return 0; }

    if (lua_type(L, 3) != LUA_TNIL && lua_type(L, 3) != LUA_TTABLE) {
        LOG_LUA_LINE("network_init_object() called with an invalid type for param 3: %s", luaL_typename(L, 3));
        return 0;
    }

    struct SyncObject* so = sync_object_init(obj, standardSync ? 4000.0f : SYNC_DISTANCE_ONLY_EVENTS);
    if (so == NULL) {
        LOG_LUA_LINE("network_init_object: Failed to allocate sync object.");
        return 0;
    }

    if (lua_type(L, 3) == LUA_TTABLE) {
        lua_pushnil(L);  // first key

        while (lua_next(L, 3) != 0) {
            // uses 'key' (at index -2) and 'value' (at index -1)
            if (lua_type(L, -1) != LUA_TSTRING) {
                LOG_LUA_LINE("Invalid type passed to network_init_object(): %s", luaL_typename(L, -1));
                lua_pop(L, 1); // pop value
                continue;
            }
            const char* fieldIdentifier = smlua_to_string(L, -1);
            if (!gSmLuaConvertSuccess) {
                LOG_LUA_LINE("Invalid field passed to network_init_object()");
                lua_pop(L, 1); // pop value
                continue;
            }

            struct LuaObjectField* data = smlua_get_object_field(LOT_OBJECT, fieldIdentifier);
            if (data == NULL) {
                data = smlua_get_custom_field(L, LOT_OBJECT, lua_gettop(L));
            }

            u8 lvtSize = 0;
            if ((data->valueType == LVT_U32) || (data->valueType == LVT_S32) || (data->valueType == LVT_F32)) { lvtSize = 32; }
            if ((data->valueType == LVT_U16) || (data->valueType == LVT_S16)) { lvtSize = 16; }
            if ((data->valueType == LVT_U8) || (data->valueType == LVT_S8)) { lvtSize = 8; }

            if (data == NULL || lvtSize == 0) {
                LOG_LUA_LINE("Invalid field passed to network_init_object(): %s", fieldIdentifier);
                lua_pop(L, 1); // pop value
                continue;
            }

            u8* field = ((u8*)(intptr_t)obj) + data->valueOffset;
            sync_object_init_field_with_size(obj, field, lvtSize);

            lua_pop(L, 1); // pop value
        }
        lua_pop(L, 1); // pop key
    }

    return 1;
}

int smlua_func_network_send_object(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }

    struct Object* obj = smlua_to_cobject(L, 1, LOT_OBJECT);
    if (!gSmLuaConvertSuccess || obj == NULL) { LOG_LUA("network_send_object: Failed to convert parameter 1"); return 0; }

    bool reliable = smlua_to_boolean(L, 2);
    if (!gSmLuaConvertSuccess) { LOG_LUA("network_send_object: Failed to convert parameter 2"); return 0; }

    struct SyncObject* so = sync_object_get(obj->oSyncID);
    if (!so || so->o != obj) {
        LOG_LUA_LINE("network_send_object: Failed to retrieve sync object.");
        return 0;
    }

    network_send_object_reliability(obj, reliable);

    return 1;
}

int smlua_func_network_send(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }
    network_send_lua_custom(true);
    return 1;
}

int smlua_func_network_send_to(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 3)) { return 0; }
    network_send_lua_custom(false);
    return 1;
}

int smlua_func_network_send_bytestring(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }
    network_send_lua_custom_bytestring(true);
    return 1;
}

int smlua_func_network_send_bytestring_to(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 3)) { return 0; }
    network_send_lua_custom_bytestring(false);
    return 1;
}

int smlua_func_set_exclamation_box_contents(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    if (lua_type(L, 1) != LUA_TTABLE) {
        LOG_LUA_LINE("Invalid type passed to set_exclamation_box(): %s", luaL_typename(L, -1));
        return 0;
    }

    struct ExclamationBoxContent exclamationBoxNewContents[EXCLAMATION_BOX_MAX_SIZE];

    u8 exclamationBoxIndex = 0;
    lua_pushnil(L); // Initial pop
    while (lua_next(L, 1)) /* Main table index */ {
        if (lua_type(L, 3) != LUA_TTABLE) {
            LOG_LUA_LINE("set_exclamation_box: Subtable is not a table (Subtable %u)", exclamationBoxIndex);
            return 0;
        }

        lua_pushnil(L); // Subtable initial pop
        bool confirm[] = { false, false, false, false, false }; /* id, unused, firstByte, model, behavior */
        while (lua_next(L, 3)) /* Subtable index */ {
            // key is index -2, value is index -1
            const char* key = smlua_to_string(L, -2);
            if (!gSmLuaConvertSuccess) {
                LOG_LUA("set_exclamation_box: Failed to convert subtable key");
                return 0;
            }

            s32 value = smlua_to_integer(L, -1);
            if (!gSmLuaConvertSuccess) {
                LOG_LUA("set_exclamation_box: Failed to convert subtable value");
                return 0;
            }

            // Fill fields
            if (strcmp(key, "id") == 0) { exclamationBoxNewContents[exclamationBoxIndex].id = value; confirm[0] = true; }
            else if (strcmp(key, "unused") == 0) { exclamationBoxNewContents[exclamationBoxIndex].unused = value; confirm[1] = true; }
            else if (strcmp(key, "firstByte") == 0) { exclamationBoxNewContents[exclamationBoxIndex].firstByte = value; confirm[2] = true; }
            else if (strcmp(key, "model") == 0) { exclamationBoxNewContents[exclamationBoxIndex].model = value; confirm[3] = true; }
            else if (strcmp(key, "behavior") == 0) { exclamationBoxNewContents[exclamationBoxIndex].behavior = value; confirm[4] = true; }
            else {
                LOG_LUA_LINE_WARNING("set_exclamation_box: Invalid key passed (Subtable %d)", exclamationBoxIndex);
            }

            lua_pop(L, 1); // Pop value
        }
        // Check if the fields have been filled
        if (!(confirm[0]) || !(confirm[3]) || !(confirm[4])) {
            LOG_LUA("set_exclamation_box: A critical component of a content (id, model, or behavior) has not been set (Subtable %d)", exclamationBoxIndex);
            return 0;
        }
        if (!(confirm[1])) { exclamationBoxNewContents[exclamationBoxIndex].unused = 0; }
        if (!(confirm[2])) { exclamationBoxNewContents[exclamationBoxIndex].firstByte = 0; }

        if (++exclamationBoxIndex == EXCLAMATION_BOX_MAX_SIZE) { // There is an edge case where the 254th element will warn even though it works just fine
            // Immediately exit if at risk for out of bounds array access.
            lua_pop(L, 1);
            LOG_LUA_LINE_WARNING("set_exclamation_box: Too many items have been set for the exclamation box. Some content spawns may be lost.");
            break;
        }
        lua_pop(L, 1); // Pop subtable
    }

    memcpy(gExclamationBoxContents, exclamationBoxNewContents, sizeof(struct ExclamationBoxContent) * exclamationBoxIndex);
    gExclamationBoxSize = exclamationBoxIndex;

    return 1;
}

int smlua_func_get_exclamation_box_contents(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }

    lua_newtable(L); // Index 1

    for (u8 i = 0; i < gExclamationBoxSize; i++) {
        lua_pushinteger(L, i); // Index 2
        lua_newtable(L); // Index 3

        lua_pushstring(L, "id");
        lua_pushinteger(L, gExclamationBoxContents[i].id);
        lua_settable(L, -3);

        lua_pushstring(L, "unused");
        lua_pushinteger(L, gExclamationBoxContents[i].unused);
        lua_settable(L, -3);

        lua_pushstring(L, "firstByte");
        lua_pushinteger(L, gExclamationBoxContents[i].firstByte);
        lua_settable(L, -3);

        lua_pushstring(L, "model");
        lua_pushinteger(L, gExclamationBoxContents[i].model);
        lua_settable(L, -3);

        lua_pushstring(L, "behavior");
        lua_pushinteger(L, gExclamationBoxContents[i].behavior);
        lua_settable(L, -3);

        lua_settable(L, 1); // Insert the subtable into the main table
    }

    return 1;
}

  //////////////
 // Textures //
//////////////

int smlua_func_get_texture_info(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    if (lua_type(L, -1) != LUA_TSTRING) {
        LOG_LUA_LINE("Invalid type passed to get_texture_info(): %s", luaL_typename(L, -1));
        lua_pop(L, 1); // pop value
        return 0;
    }

    struct TextureInfo texInfo = { 0 };
    const char* textureName = smlua_to_string(L, -1);
    if (!dynos_texture_get(textureName, &texInfo)) {
        LOG_LUA_LINE("Could not find texture info for '%s'", textureName);
        return 0;
    }

    lua_newtable(L);

    lua_pushstring(L, "texture");
    smlua_push_pointer(L, LVT_TEXTURE_P, (void *) texInfo.texture, NULL);
    lua_settable(L, -3);

    lua_pushstring(L, "width");
    lua_pushinteger(L, texInfo.width);
    lua_settable(L, -3);

    lua_pushstring(L, "height");
    lua_pushinteger(L, texInfo.height);
    lua_settable(L, -3);

    lua_pushstring(L, "format");
    lua_pushinteger(L, texInfo.format);
    lua_settable(L, -3);

    lua_pushstring(L, "size");
    lua_pushinteger(L, texInfo.size);
    lua_settable(L, -3);

    lua_pushstring(L, "name");
    lua_pushstring(L, texInfo.name);
    lua_settable(L, -3);

    return 1;
}

int smlua_func_texture_override_set(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }

    const char* textureName = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("texture_override_set: Failed to convert parameter 1"); return 0; }

    struct TextureInfo *overrideTexInfo = smlua_to_texture_info(L, 2);
    if (!overrideTexInfo || !gSmLuaConvertSuccess) { LOG_LUA("texture_override_set: Failed to convert parameter 2"); return 0; }

    dynos_texture_override_set(textureName, overrideTexInfo);

    return 1;
}

int smlua_func_texture_override_reset(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    const char* textureName = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("texture_override_reset: Failed to convert parameter 1"); return 0; }

    dynos_texture_override_reset(textureName);

    return 1;
}

  ////////////////////////////////
 // level script preprocessing //
////////////////////////////////

struct LuaLevelScriptParse {
    int reference;
    struct Mod* mod;
    struct ModFile* modFile;
};

struct LuaLevelScriptParse sLevelScriptParse = { 0 };

static bool smlua_func_level_find_lua_param(u64 *param, void *cmd, u32 offset, u32 luaParams, u32 luaParamFlag) {
    *param = dynos_level_cmd_get(cmd, offset);
    if (luaParams & luaParamFlag) {
        const char *paramStr = dynos_level_get_token(*param);
        gSmLuaConvertSuccess = true;
        *param = smlua_get_integer_mod_variable(gLevelScriptModIndex, paramStr);
        if (!gSmLuaConvertSuccess) {
            gSmLuaConvertSuccess = true;
            *param = smlua_get_any_integer_mod_variable(paramStr);
        }
        if (!gSmLuaConvertSuccess) {
            return false;
        }
    }
    return true;
}

#define smlua_func_level_get_lua_param(name, ptype, flag) \
    u64 name##Param; \
    if (!smlua_func_level_find_lua_param(&name##Param, cmd, flag##_OFFSET(type), luaParams, flag)) { \
        break; \
    } \
    ptype name = (ptype) name##Param;

s32 smlua_func_level_script_parse_callback(u8 type, void *cmd) {
    u32 areaIndex, bhvId, bhvArgs, bhvModelId;
    s16 bhvPosX, bhvPosY, bhvPosZ;
    s32 bhvPitch, bhvYaw, bhvRoll;
    bool area = false, bhv = false;
    MacroObject *macroData = NULL;

    // Gather arguments
    switch (type) {

        // AREA
        case 0x1F: {
            areaIndex = dynos_level_cmd_get(cmd, 2);
            area = true;
        } break;

        // OBJECT, OBJECT_WITH_ACTS
        case 0x24: {
            const BehaviorScript *bhvPtr = (const BehaviorScript *) dynos_level_cmd_get(cmd, 20);
            if (bhvPtr) {
                bhvId = get_id_from_behavior(bhvPtr);
                if (bhvId == id_bhv_max_count) {
                    bhvId = get_id_from_vanilla_behavior(bhvPtr); // for behaviors with no id in the script (e.g. bhvInstantActiveWarp)
                }
                bhvArgs = dynos_level_cmd_get(cmd, 16);
                bhvModelId = dynos_level_cmd_get(cmd, 3);
                bhvPosX = dynos_level_cmd_get(cmd, 4);
                bhvPosY = dynos_level_cmd_get(cmd, 6);
                bhvPosZ = dynos_level_cmd_get(cmd, 8);
                bhvPitch = (dynos_level_cmd_get(cmd, 10) * 0x8000) / 180;
                bhvYaw   = (dynos_level_cmd_get(cmd, 12) * 0x8000) / 180;
                bhvRoll  = (dynos_level_cmd_get(cmd, 14) * 0x8000) / 180;
                bhv = true;
            }
        } break;

        // OBJECT_EXT, OBJECT_WITH_ACTS_EXT
        // OBJECT_EXT2, OBJECT_WITH_ACTS_EXT2
        // OBJECT_EXT_LUA_PARAMS
        case 0x3F:
        case 0x40:
        case 0x43: {
            if (gLevelScriptModIndex != -1) {
                u16 luaParams = (
                    type == 0x3F ? OBJECT_EXT_LUA_BEHAVIOR : (
                    type == 0x40 ? OBJECT_EXT_LUA_BEHAVIOR | OBJECT_EXT_LUA_MODEL : (
                    dynos_level_cmd_get(cmd, 2)
                )));

                smlua_func_level_get_lua_param(modelId, u32, OBJECT_EXT_LUA_MODEL);
                smlua_func_level_get_lua_param(posX, s16, OBJECT_EXT_LUA_POS_X);
                smlua_func_level_get_lua_param(posY, s16, OBJECT_EXT_LUA_POS_Y);
                smlua_func_level_get_lua_param(posZ, s16, OBJECT_EXT_LUA_POS_Z);
                smlua_func_level_get_lua_param(angleX, s16, OBJECT_EXT_LUA_ANGLE_X);
                smlua_func_level_get_lua_param(angleY, s16, OBJECT_EXT_LUA_ANGLE_Y);
                smlua_func_level_get_lua_param(angleZ, s16, OBJECT_EXT_LUA_ANGLE_Z);
                smlua_func_level_get_lua_param(behParam, u32, OBJECT_EXT_LUA_BEH_PARAMS);
                smlua_func_level_get_lua_param(behavior, uintptr_t, OBJECT_EXT_LUA_BEHAVIOR);

                bhvArgs = behParam;
                bhvModelId = modelId;
                bhvPosX = posX;
                bhvPosY = posY;
                bhvPosZ = posZ;
                bhvPitch = angleX;
                bhvYaw = angleY;
                bhvRoll = angleZ;
                if (luaParams & OBJECT_EXT_LUA_BEHAVIOR) {
                    bhvId = (u32) behavior;
                } else {
                    bhvId = get_id_from_behavior((const BehaviorScript *) behavior);
                    if (bhvId == id_bhv_max_count) {
                        bhvId = get_id_from_vanilla_behavior((const BehaviorScript *) behavior);
                    }
                }

                bhv = true;
            }
        } break;

        // MACRO_OBJECTS
        case 0x39: {
            macroData = (MacroObject *) dynos_level_cmd_get(cmd, 4);
        } break;

        // None of the above
        default: return 0;
    }

    // Retrieve Lua state
    lua_State* L = gLuaState;
    if (L == NULL) { return 0; }
    struct LuaLevelScriptParse* preprocess = &sLevelScriptParse;
    lua_rawgeti(L, LUA_REGISTRYINDEX, preprocess->reference);

    // Push 'areaIndex'
    if (area) {
        lua_pushinteger(L, areaIndex);
    } else {
        lua_pushnil(L);
    }

    // Push 'bhvData'
    if (bhv) {
        lua_newtable(L);
        smlua_push_integer_field(-2, "behavior", bhvId);
        smlua_push_integer_field(-2, "behaviorArg", bhvArgs);
        smlua_push_integer_field(-2, "model", bhvModelId);
        smlua_push_integer_field(-2, "posX", bhvPosX);
        smlua_push_integer_field(-2, "posY", bhvPosY);
        smlua_push_integer_field(-2, "posZ", bhvPosZ);
        smlua_push_integer_field(-2, "pitch", bhvPitch);
        smlua_push_integer_field(-2, "yaw", bhvYaw);
        smlua_push_integer_field(-2, "roll", bhvRoll);
    } else {
        lua_pushnil(L);
    }

    // Push 'macroBhvIds' and 'macroBhvArgs' and 'macroBhvModels'
    if (macroData) {
        lua_newtable(L);
        s32 macroBhvIdsIdx = lua_gettop(L);
        lua_newtable(L);
        s32 macroBhvArgsIdx = lua_gettop(L);
        lua_newtable(L);
        s32 macroBhvModelsIdx = lua_gettop(L);
        for (s32 i = 0; *macroData != MACRO_OBJECT_END(); macroData += 5, i++) {
            s32 presetId = (s32) ((macroData[0] & 0x1FF) - 0x1F);
            s32 presetParams = MacroObjectPresets[presetId].param;
            s32 objParams = (macroData[4] & 0xFF00) | (presetParams & 0x00FF);
            s32 bhvParams = ((objParams & 0x00FF) << 16) | (objParams & 0xFF00);
            lua_pushinteger(L, i);
            lua_pushinteger(L, get_id_from_behavior(MacroObjectPresets[presetId].behavior));
            lua_settable(L, macroBhvIdsIdx);
            lua_pushinteger(L, i);
            lua_pushinteger(L, bhvParams);
            lua_settable(L, macroBhvArgsIdx);
            lua_pushinteger(L, i);
            lua_pushinteger(L, MacroObjectPresets[presetId].model);
            lua_settable(L, macroBhvModelsIdx);
        }
    } else {
        lua_pushnil(L);
        lua_pushnil(L);
        lua_pushnil(L);
    }

    // call the callback
    if (0 != smlua_call_hook(L, 5, 0, 0, preprocess->mod, preprocess->modFile)) {
        LOG_LUA("Failed to call the callback behaviors: %u", type);
        return 0;
    }
    return 0;
}

void smlua_func_level_script_parse(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return; }

    lua_Integer levelNum = smlua_to_integer(L, 1);
    if (!gSmLuaConvertSuccess) {
        LOG_LUA_LINE("Invalid level script name");
        return;
    }

    struct LuaLevelScriptParse* preprocess = &sLevelScriptParse;
    preprocess->reference = LUA_NOREF;

    lua_pushvalue(L, 2);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);

    if (ref == -1) {
        LOG_LUA_LINE("Level Script Parse: %lld tried to parse using undefined function", levelNum);
        return;
    }

    preprocess->reference = ref;
    preprocess->mod = gLuaActiveMod;
    preprocess->modFile = gLuaActiveModFile;

    void *script = dynos_level_get_script(levelNum);
    if (script == NULL) {
        LOG_LUA("Failed to find script: %lld", levelNum);
        return;
    }
    s32 modIndex = dynos_level_get_mod_index(levelNum);

    // Back up current values
    LevelScript *currLevelScript = gLevelScriptActive;
    s32 currModIndex = gLevelScriptModIndex;

    // Parse script
    gLevelScriptActive = (LevelScript *) script;
    gLevelScriptModIndex = modIndex;
    dynos_level_parse_script(script, smlua_func_level_script_parse_callback);

    // Restore current values
    gLevelScriptActive = currLevelScript;
    gLevelScriptModIndex = currModIndex;
}

  ///////////////////////
 // custom animations //
///////////////////////

static u16 *smlua_to_u16_list(lua_State* L, int index, u32* length) {

    // Get number of values
    *length = lua_rawlen(L, index);
    if (!*length) { LOG_LUA("smlua_to_u16_list: Table must not be empty"); return NULL; }
    u16 *values = calloc(*length, sizeof(u16));

    // Retrieve values
    lua_pushnil(L);
    s32 top = lua_gettop(L);
    while (lua_next(L, index) != 0) {
        int indexKey = lua_gettop(L) - 1;
        int indexValue = lua_gettop(L) - 0;

        s32 key = smlua_to_integer(L, indexKey);
        if (!gSmLuaConvertSuccess) {
            LOG_LUA("smlua_to_u16_list: Failed to convert table key");
            free(values);
            return 0;
        }

        u16 value = smlua_to_integer(L, indexValue);
        if (!gSmLuaConvertSuccess) {
            LOG_LUA("smlua_to_u16_list: Failed to convert table value");
            free(values);
            return 0;
        }

        values[key - 1] = value;
        lua_settop(L, top);
    }
    lua_settop(L, top);
    return values;
}

int smlua_func_smlua_anim_util_register_animation(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 8)) { return 0; }

    const char *name = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'name'"); return 0; }

    s16 flags = smlua_to_integer(L, 2);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'flags'"); return 0; }

    s16 animYTransDivisor = smlua_to_integer(L, 3);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'animYTransDivisor'"); return 0; }

    s16 startFrame = smlua_to_integer(L, 4);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'startFrame'"); return 0; }

    s16 loopStart = smlua_to_integer(L, 5);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'loopStart'"); return 0; }

    s16 loopEnd = smlua_to_integer(L, 6);
    if (!gSmLuaConvertSuccess) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'loopEnd'"); return 0; }

    u32 valuesLength = 0;
    u16 *values = (u16 *) smlua_to_u16_list(L, 7, &valuesLength);
    if (!values) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'values'"); return 0; }

    u32 indexLength = 0;
    u16 *index = (u16 *) smlua_to_u16_list(L, 8, &indexLength);
    if (!index) { LOG_LUA("smlua_anim_util_register_animation: Failed to convert parameter 'index'"); free(values); return 0; }

    smlua_anim_util_register_animation(name, flags, animYTransDivisor, startFrame, loopStart, loopEnd, values, valuesLength, index, indexLength);

    return 1;
}

  /////////////
 // console //
/////////////

int smlua_func_log_to_console(lua_State* L) {
    if (!smlua_functions_valid_param_range(L, 1, 2)) { return 0; }

    int paramCount = lua_gettop(L);

    const char* message = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("log_to_console: Failed to convert parameter 1 for function"); return 0; }

    enum ConsoleMessageLevel level = CONSOLE_MESSAGE_INFO;
    if (paramCount >= 2) {
        level = smlua_to_integer(L, 2);
        if (!gSmLuaConvertSuccess) { LOG_LUA("log_to_console: Failed to convert parameter 2 for function"); return 0; }
    }

    djui_console_message_create(message, level);

    return 1;
}

  ////////////////////
 // scroll targets //
////////////////////

int smlua_func_add_scroll_target(lua_State* L) {
    // add_scroll_target used to require offset and size of the vertex buffer to be used
    if (!smlua_functions_valid_param_range(L, 2, 4)) { return 0; }
    int paramCount = lua_gettop(L);

    u32 index = smlua_to_integer(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("add_scroll_target: Failed to convert parameter 1 for function"); return 0; }
    const char* name = smlua_to_string(L, 2);
    if (!gSmLuaConvertSuccess) { LOG_LUA("add_scroll_target: Failed to convert parameter 2 for function"); return 0; }

    // If the offset and size parameters are provided, use them, although they aren't required.
    u32 offset = 0;
    u32 size = 0;
    switch (paramCount) {
        case 4:
            size = smlua_to_integer(L, 4);
        case 3:
            offset = smlua_to_integer(L, 3);
            break;
    }

    dynos_add_scroll_target(index, name, offset, size);

    return 1;
}

  /////////////
 // raycast //
/////////////

int smlua_func_collision_find_surface_on_ray(lua_State* L) {
    if (!smlua_functions_valid_param_range(L, 6, 7)) { return 0; }
    int paramCount = lua_gettop(L);

    f32 startX = smlua_to_number(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 1"); return 0; }
    f32 startY = smlua_to_number(L, 2);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 2"); return 0; }
    f32 startZ = smlua_to_number(L, 3);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 3"); return 0; }
    f32 dirX = smlua_to_number(L, 4);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 4"); return 0; }
    f32 dirY = smlua_to_number(L, 5);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 5"); return 0; }
    f32 dirZ = smlua_to_number(L, 6);
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 6"); return 0; }
    f32 precision = paramCount == 7 ? smlua_to_number(L, 7) : 3.0f;
    if (!gSmLuaConvertSuccess) { LOG_LUA("collision_find_surface_on_ray: Failed to convert parameter 7"); return 0; }

    smlua_push_object(L, LOT_RAYINTERSECTIONINFO, collision_find_surface_on_ray(startX, startY, startZ, dirX, dirY, dirZ, precision), NULL);

    return 1;
}

  ////////////////
 // graph node //
////////////////

typedef struct { s16 type; u16 lot; } GraphNodeLot;
static GraphNodeLot graphNodeLots[] = {
    { GRAPH_NODE_TYPE_ANIMATED_PART, LOT_GRAPHNODEANIMATEDPART },
    { GRAPH_NODE_TYPE_BACKGROUND, LOT_GRAPHNODEBACKGROUND },
    { GRAPH_NODE_TYPE_BILLBOARD, LOT_GRAPHNODEBILLBOARD },
    { GRAPH_NODE_TYPE_CAMERA, LOT_GRAPHNODECAMERA },
    { GRAPH_NODE_TYPE_CULLING_RADIUS, LOT_GRAPHNODECULLINGRADIUS },
    { GRAPH_NODE_TYPE_DISPLAY_LIST, LOT_GRAPHNODEDISPLAYLIST },
    { GRAPH_NODE_TYPE_FUNCTIONAL, LOT_FNGRAPHNODE },
    { GRAPH_NODE_TYPE_GENERATED_LIST, LOT_GRAPHNODEGENERATED },
    { GRAPH_NODE_TYPE_HELD_OBJ, LOT_GRAPHNODEHELDOBJECT },
    { GRAPH_NODE_TYPE_LEVEL_OF_DETAIL, LOT_GRAPHNODELEVELOFDETAIL },
    { GRAPH_NODE_TYPE_MASTER_LIST, LOT_GRAPHNODEMASTERLIST },
    { GRAPH_NODE_TYPE_OBJECT, LOT_GRAPHNODEOBJECT },
    { GRAPH_NODE_TYPE_OBJECT_PARENT, LOT_GRAPHNODEOBJECTPARENT },
    { GRAPH_NODE_TYPE_ORTHO_PROJECTION, LOT_GRAPHNODEORTHOPROJECTION },
    { GRAPH_NODE_TYPE_PERSPECTIVE, LOT_GRAPHNODEPERSPECTIVE },
    { GRAPH_NODE_TYPE_ROOT, LOT_GRAPHNODE },
    { GRAPH_NODE_TYPE_ROTATION, LOT_GRAPHNODEROTATION },
    { GRAPH_NODE_TYPE_SCALE, LOT_GRAPHNODESCALE },
    { GRAPH_NODE_TYPE_SHADOW, LOT_GRAPHNODESHADOW },
    { GRAPH_NODE_TYPE_START, LOT_GRAPHNODESTART },
    { GRAPH_NODE_TYPE_SWITCH_CASE, LOT_GRAPHNODESWITCHCASE },
    { GRAPH_NODE_TYPE_TRANSLATION, LOT_GRAPHNODETRANSLATION },
    { GRAPH_NODE_TYPE_TRANSLATION_ROTATION, LOT_GRAPHNODETRANSLATIONROTATION },
    { GRAPH_NODE_TYPE_BONE, LOT_GRAPHNODEBONE },
};

int smlua_func_cast_graph_node(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    struct GraphNode* graphNode;

    if (smlua_is_cobject(L, 1, LOT_GRAPHNODE)) {
        graphNode = (struct GraphNode*)smlua_to_cobject(L, 1, LOT_GRAPHNODE);
        if (!gSmLuaConvertSuccess) { LOG_LUA("cast_graph_node: Failed to convert parameter 1"); return 0; }
    } else if (smlua_is_cobject(L, 1, LOT_FNGRAPHNODE)) {
        graphNode = (struct GraphNode*)smlua_to_cobject(L, 1, LOT_FNGRAPHNODE);
        if (!gSmLuaConvertSuccess) { LOG_LUA("cast_graph_node: Failed to convert parameter 1"); return 0; }
    } else {
        LOG_LUA("cast_graph_node: Failed to convert parameter 1");
        return 0;
    }

    u16 lot = 0;
    for (u8 i = 0; i < ARRAY_COUNT(graphNodeLots); i++) {
        if (graphNode->type != graphNodeLots[i].type) continue;
        lot = graphNodeLots[i].lot;
        break;
    }
    if (lot == 0) {
        LOG_LUA("cast_graph_node: Invalid GraphNode type");
        return 0;
    }

    smlua_push_object(L, lot, graphNode, NULL);

    // Register this graph node as modified so it can be reset later
    dynos_actor_register_modified_graph_node(graphNode);

    return 1;
}

  /////////////
 // strings //
/////////////

int smlua_func_get_uncolored_string(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }

    const char *str = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) { LOG_LUA("get_uncolored_string: Failed to convert parameter 1"); return 0; }

    char *strNoColor = str_remove_color_codes(str);
    lua_pushstring(L, strNoColor);
    free(strNoColor);

    return 1;
}

  //////////////////
 // display list //
//////////////////

static int get_gfx_command_specifiers_count(const char *command) {
    int count = 0;
    for (; *command; count += (*command == '%'), command++);
    return count;
}

int smlua_func_gfx_set_command(lua_State* L) {
    int top = lua_gettop(L);
    if (top < 2) {
        LOG_LUA_LINE("gfx_set_command: Improper param count: Expected at least 2, Received %u", top);
        return 0;
    }

    Gfx* gfx = smlua_to_cobject(L, 1, LOT_GFX);
    if (!gSmLuaConvertSuccess || !gfx) {
        LOG_LUA_LINE("gfx_set_command: Failed to convert parameter %u", 1);
        return 0;
    }

    const char *command = smlua_to_string(L, 2);
    if (!gSmLuaConvertSuccess) {
        LOG_LUA_LINE("gfx_set_command: Failed to convert parameter %u", 2);
        return 0;
    }

    // Compare the number of provided parameters to the number of specifiers in the command
    int paramCount = top - 2;
    int specifiersCount = get_gfx_command_specifiers_count(command);
    if (specifiersCount != paramCount) {
        LOG_LUA_LINE("gfx_set_command: Command \"%s\": Invalid number of command parameters: Expected %u, provided %u", command, specifiersCount, paramCount);
        return 0;
    }

    // Parse the command
    const u32 errorSize = 0x400;
    char errorMsg[errorSize];
    if (!dynos_smlua_parse_gfx_command(L, gfx, command, specifiersCount != 0, errorMsg, errorSize)) {
        LOG_LUA_LINE("gfx_set_command: Command \"%s\": %s", command, errorMsg);
        return 0;
    }

    return 1;
}

  //////////
 // mb64 //
//////////

/**
 * mb64_load_file(path) → bool
 *
 * Lua callable: load an .mb64 level file via libmb64.
 * Returns true on success, false on failure.
 * The loaded level is accessible as the global gMb64Level from C.
 */
static bool smlua_mb64_client_load_allowed(const char *functionName, bool hostSynced) {
    if (network_is_server() || hostSynced) {
        return true;
    }

    LOG_LUA_LINE("%s: clients cannot initiate MB64 level loads; waiting for host sync", functionName);
    return false;
}

static int smlua_mb64_load_file_common(lua_State* L, bool hostSynced) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* path = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || path == NULL) {
        LOG_LUA("mb64_load_file: invalid path argument");
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!smlua_mb64_client_load_allowed("mb64_load_file", hostSynced)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    int ok = mb64_integration_load(path);
    LOG_INFO("MB64 mod: %s(\"%s\") -> %s",
             hostSynced ? "mb64_load_host_synced_file" : "mb64_load_file",
             path, ok ? "ok" : "fail");
    lua_pushboolean(L, ok);
    return 1;
}

int smlua_func_mb64_load_file(lua_State* L) {
    return smlua_mb64_load_file_common(L, false);
}

int smlua_func_mb64_load_host_synced_file(lua_State* L) {
    return smlua_mb64_load_file_common(L, true);
}

/**
 * mb64_request_load_file(path) -> bool
 *
 * Lua callable: queue an .mb64 level file load for the MB64 integration hook.
 * This is intended for in-session reloads, where loading directly from a Lua
 * update callback can race the active area/object update.
 */
static int smlua_mb64_request_load_file_common(lua_State* L, bool hostSynced) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* path = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || path == NULL) {
        LOG_LUA("mb64_request_load_file: invalid path argument");
        lua_pushboolean(L, 0);
        return 1;
    }
    if (!smlua_mb64_client_load_allowed("mb64_request_load_file", hostSynced)) {
        lua_pushboolean(L, 0);
        return 1;
    }
    int ok = hostSynced
        ? mb64_integration_request_host_synced_load(path)
        : mb64_integration_request_load(path);
    LOG_INFO("MB64 mod: %s(\"%s\") -> %s",
             hostSynced ? "mb64_request_host_synced_load_file" : "mb64_request_load_file",
             path, ok ? "queued" : "fail");
    lua_pushboolean(L, ok);
    return 1;
}

int smlua_func_mb64_request_load_file(lua_State* L) {
    return smlua_mb64_request_load_file_common(L, false);
}

int smlua_func_mb64_request_host_synced_load_file(lua_State* L) {
    return smlua_mb64_request_load_file_common(L, true);
}

/**
 * mb64_get_env(name) -> string or nil
 *
 * Narrow environment bridge for the MB64 loader mod. Only MB64-prefixed
 * variables are exposed so ordinary mods do not get a general getenv helper.
 */
int smlua_func_mb64_get_env(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* name = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || name == NULL || strncmp(name, "MB64_", 5) != 0) {
        lua_pushnil(L);
        return 1;
    }
    const char* value = getenv(name);
    if (value == NULL || value[0] == '\0') {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, value);
    return 1;
}

int smlua_func_mb64_active_mod_file_path(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* relativePath = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || relativePath == NULL || gLuaActiveMod == NULL) {
        lua_pushnil(L);
        return 1;
    }

    char normPath[SYS_MAX_PATH] = { 0 };
    if (snprintf(normPath, sizeof(normPath), "%s", relativePath) < 0) {
        lua_pushnil(L);
        return 1;
    }
    normalize_path(normPath);

    for (s32 i = 0; i < gLuaActiveMod->fileCount; i++) {
        struct ModFile* file = &gLuaActiveMod->files[i];
        char normRelative[SYS_MAX_PATH] = { 0 };
        if (snprintf(normRelative, sizeof(normRelative), "%s", file->relativePath) < 0) {
            continue;
        }
        normalize_path(normRelative);
        if (strcmp(normRelative, normPath) != 0) { continue; }
        if (file->cachedPath != NULL && file->cachedPath[0] != '\0') {
            lua_pushstring(L, file->cachedPath);
            return 1;
        }

        char fullPath[SYS_MAX_PATH] = { 0 };
        if (!concat_path(fullPath, gLuaActiveMod->basePath, file->relativePath)) {
            lua_pushnil(L);
            return 1;
        }
        lua_pushstring(L, fullPath);
        return 1;
    }

    lua_pushnil(L);
    return 1;
}

static bool mb64_level_filename_matches(const char* name) {
    if (name == NULL) { return false; }
    size_t len = strlen(name);
    if (len <= 5) { return false; }
    const char* ext = name + len - 5;
    return ext[0] == '.'
        && (ext[1] == 'm' || ext[1] == 'M')
        && (ext[2] == 'b' || ext[2] == 'B')
        && (ext[3] == '6')
        && (ext[4] == '4');
}

static u64 mb64_hash_update(u64 hash, const u8* data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        hash ^= data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static bool mb64_level_file_hash(const char* path, u64* outHash, u64* outSize) {
    FILE* fp = fopen(path, "rb");
    if (fp == NULL) { return false; }

    u64 hash = 1469598103934665603ULL;
    u64 size = 0;
    u8 buffer[4096];
    size_t read = 0;
    while ((read = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
        hash = mb64_hash_update(hash, buffer, read);
        size += read;
    }
    bool ok = !ferror(fp);
    fclose(fp);
    if (!ok) { return false; }

    if (outHash != NULL) { *outHash = hash; }
    if (outSize != NULL) { *outSize = size; }
    return true;
}

static void mb64_push_file_info(lua_State* L, const char* path) {
    u64 hash = 0;
    u64 size = 0;
    char hashString[17] = { 0 };
    bool ok = path != NULL
        && path[0] != '\0'
        && mb64_level_filename_matches(sys_file_name(path))
        && mb64_level_file_hash(path, &hash, &size);

    lua_newtable(L);
    lua_pushboolean(L, ok);
    lua_setfield(L, -2, "exists");
    if (!ok) { return; }

    snprintf(hashString, sizeof(hashString), "%016llx", (unsigned long long)hash);
    lua_pushnumber(L, (lua_Number)size);
    lua_setfield(L, -2, "size");
    lua_pushstring(L, hashString);
    lua_setfield(L, -2, "hash");
    lua_pushstring(L, sys_file_name(path));
    lua_setfield(L, -2, "name");
}

static void mb64_sanitize_level_filename(char* dst, size_t dstSize, const char* name) {
    const char* base = sys_file_name(name != NULL && name[0] != '\0' ? name : "level.mb64");
    size_t out = 0;
    for (size_t i = 0; base[i] != '\0' && out + 1 < dstSize; i++) {
        char c = base[i];
        bool ok = (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z')
            || (c >= '0' && c <= '9')
            || c == '.' || c == '-' || c == '_';
        dst[out++] = ok ? c : '_';
    }
    dst[out] = '\0';
    if (!mb64_level_filename_matches(dst)) {
        snprintf(dst, dstSize, "level.mb64");
    }
}

static bool mb64_cache_path(char* out, size_t outSize, const char* name, const char* hash) {
    char cacheDir[SYS_MAX_PATH] = { 0 };
    char filename[SYS_MAX_PATH] = { 0 };
    char safeName[SYS_MAX_PATH] = { 0 };
    mb64_sanitize_level_filename(safeName, sizeof(safeName), name);

    if (snprintf(cacheDir, sizeof(cacheDir), "%s", fs_get_write_path("mb64")) < 0) {
        return false;
    }
    normalize_path(cacheDir);
    if (!fs_sys_dir_exists(cacheDir) && !fs_sys_mkdir(cacheDir)) {
        return false;
    }

    snprintf(filename, sizeof(filename), "%.*s.%.*s.mb64",
             (int)MIN(strlen(safeName), (size_t)96), safeName,
             16, hash != NULL ? hash : "unknown");
    if (!concat_path(out, cacheDir, filename)) {
        return false;
    }
    normalize_path(out);
    return true;
}

int smlua_func_mb64_level_file_info(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* path = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess) {
        lua_newtable(L);
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "exists");
        return 1;
    }
    mb64_push_file_info(L, path);
    return 1;
}

int smlua_func_mb64_level_read_chunk(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 3)) { return 0; }
    const char* path = smlua_to_string(L, 1);
    u64 offset = (u64)smlua_to_integer(L, 2);
    u64 requested = (u64)smlua_to_integer(L, 3);
    if (!gSmLuaConvertSuccess || path == NULL || !mb64_level_filename_matches(sys_file_name(path))) {
        lua_pushnil(L);
        return 1;
    }
    if (requested > 1800) { requested = 1800; }

    FILE* fp = fopen(path, "rb");
    if (fp == NULL) {
        lua_pushnil(L);
        return 1;
    }
    if (fseek(fp, (long)offset, SEEK_SET) != 0) {
        fclose(fp);
        lua_pushnil(L);
        return 1;
    }

    u8 buffer[1800];
    size_t read = fread(buffer, 1, requested, fp);
    bool ok = !ferror(fp);
    fclose(fp);
    if (!ok || read == 0) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushlstring(L, (const char*)buffer, read);
    return 1;
}

int smlua_func_mb64_level_cache_path(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }
    const char* name = smlua_to_string(L, 1);
    const char* hash = smlua_to_string(L, 2);
    if (!gSmLuaConvertSuccess || name == NULL || hash == NULL) {
        lua_pushnil(L);
        return 1;
    }
    char path[SYS_MAX_PATH] = { 0 };
    if (!mb64_cache_path(path, sizeof(path), name, hash)) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushstring(L, path);
    return 1;
}

int smlua_func_mb64_level_write_chunk(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 5)) { return 0; }
    const char* name = smlua_to_string(L, 1);
    const char* hash = smlua_to_string(L, 2);
    u64 totalSize = (u64)smlua_to_integer(L, 3);
    u64 offset = (u64)smlua_to_integer(L, 4);
    size_t chunkSize = 0;
    const char* chunk = lua_tolstring(L, 5, &chunkSize);
    if (!gSmLuaConvertSuccess || name == NULL || hash == NULL || chunk == NULL || chunkSize == 0) {
        lua_pushnil(L);
        return 1;
    }

    char path[SYS_MAX_PATH] = { 0 };
    if (!mb64_cache_path(path, sizeof(path), name, hash)) {
        lua_pushnil(L);
        return 1;
    }

    FILE* fp = fopen(path, offset == 0 ? "wb" : "r+b");
    if (fp == NULL) {
        lua_pushnil(L);
        return 1;
    }
    bool ok = fseek(fp, (long)offset, SEEK_SET) == 0
        && fwrite(chunk, 1, chunkSize, fp) == chunkSize
        && fflush(fp) == 0;
    fclose(fp);
    if (!ok) {
        lua_pushnil(L);
        return 1;
    }

    u64 actualHash = 0;
    u64 actualSize = 0;
    char actualHashString[17] = { 0 };
    bool complete = mb64_level_file_hash(path, &actualHash, &actualSize) && actualSize == totalSize;
    if (complete) {
        snprintf(actualHashString, sizeof(actualHashString), "%016llx", (unsigned long long)actualHash);
        complete = strcmp(actualHashString, hash) == 0;
    }

    lua_newtable(L);
    lua_pushstring(L, path);
    lua_setfield(L, -2, "path");
    lua_pushboolean(L, complete);
    lua_setfield(L, -2, "complete");
    lua_pushnumber(L, (lua_Number)actualSize);
    lua_setfield(L, -2, "size");
    return 1;
}

/**
 * mb64_list_levels(dir) -> table
 *
 * Narrow directory listing bridge for the MB64 loader mod. It only returns
 * regular-looking .mb64 filenames from the supplied directory.
 */
int smlua_func_mb64_list_levels(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* dirPath = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || dirPath == NULL || dirPath[0] == '\0') {
        lua_newtable(L);
        return 1;
    }

    lua_newtable(L);
    DIR* dir = opendir(dirPath);
    if (dir == NULL) {
        return 1;
    }

    int outIndex = 1;
    struct dirent* entry = NULL;
    while ((entry = readdir(dir)) != NULL) {
        if (!mb64_level_filename_matches(entry->d_name)) { continue; }

        char path[SYS_MAX_PATH];
        int written = snprintf(path, sizeof(path), "%s/%s", dirPath, entry->d_name);
        if (written < 0 || written >= (int) sizeof(path)) { continue; }

        lua_newtable(L);
        lua_pushstring(L, entry->d_name);
        lua_setfield(L, -2, "name");
        lua_pushstring(L, path);
        lua_setfield(L, -2, "path");
        lua_rawseti(L, -2, outIndex++);
    }

    closedir(dir);
    return 1;
}

/**
 * mb64_e2e_mark_selector_visible(count, selected) -> nil
 *
 * Test-only acknowledgement used by the MB64 selector E2E. The destination is
 * restricted to MB64_E2E_SELECTOR_ACK_FILE so normal mods do not get a general
 * file-write primitive.
 */
int smlua_func_mb64_e2e_mark_selector_visible(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }
    s32 count = smlua_to_integer(L, 1);
    const char* selected = smlua_to_string(L, 2);
    if (!gSmLuaConvertSuccess || selected == NULL) { return 0; }

    const char* path = getenv("MB64_E2E_SELECTOR_ACK_FILE");
    if (path == NULL || path[0] == '\0') { return 0; }

    FILE* fp = fopen(path, "w");
    if (fp == NULL) { return 0; }
    fprintf(fp, "visible=1\ncount=%d\nselected=%s\n", count, selected);
    fclose(fp);
    return 0;
}

int smlua_func_mb64_open_active_mod_menu(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    if (gLuaActiveMod == NULL) { return 0; }

    djui_open_pause_menu();
    djui_panel_mod_menu_mod_create_for_index(gLuaActiveMod->index);
    return 0;
}

int smlua_func_mb64_e2e_open_active_mod_menu(lua_State* L) {
    return smlua_func_mb64_open_active_mod_menu(L);
}

int smlua_func_mb64_close_active_menu(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    if (djui_panel_is_active()) {
        djui_panel_shutdown();
    }
    return 0;
}

/**
 * mb64_e2e_read_command() -> string or nil
 *
 * Test-only command bridge used by the MB64 E2E harness. The source is
 * restricted to MB64_E2E_COMMAND_FILE so normal mods do not get a general
 * file-read primitive.
 */
int smlua_func_mb64_e2e_read_command(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }

    const char* path = getenv("MB64_E2E_COMMAND_FILE");
    if (path == NULL || path[0] == '\0') {
        lua_pushnil(L);
        return 1;
    }

    FILE* fp = fopen(path, "r");
    if (fp == NULL) {
        lua_pushnil(L);
        return 1;
    }

    char command[SYS_MAX_PATH + 16];
    size_t read = fread(command, 1, sizeof(command) - 1, fp);
    fclose(fp);
    command[read] = '\0';
    if (read == 0) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushstring(L, command);
    return 1;
}

/**
 * mb64_e2e_read_focus_file(path) -> line or nil
 *
 * Narrow E2E file hook. The loader Lua mod owns focus env lookup, request
 * parsing, dedupe, and dispatch; C only reads the Lua-selected focus file path
 * because the mod runtime does not always expose Lua's standard io library.
 */
int smlua_func_mb64_e2e_read_focus_file(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    const char* path = smlua_to_string(L, 1);
    if (!gSmLuaConvertSuccess || path == NULL || path[0] == '\0') {
        lua_pushnil(L);
        return 1;
    }

    FILE* fp = fopen(path, "r");
    if (fp == NULL) {
        lua_pushnil(L);
        return 1;
    }

    char line[64] = { 0 };
    char* result = fgets(line, sizeof(line), fp);
    fclose(fp);
    if (result == NULL) {
        lua_pushnil(L);
        return 1;
    }

    line[strcspn(line, "\r\n")] = '\0';
    lua_pushstring(L, line);
    return 1;
}

/**
 * mb64_e2e_request_focus(target, serial) -> nil
 *
 * Narrow E2E focus hook. The loader Lua mod owns focus request source polling;
 * C only owns target lookup and engine camera/Mario placement internals.
 */
int smlua_func_mb64_e2e_request_focus(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 2)) { return 0; }
    const char* target = smlua_to_string(L, 1);
    int serial = smlua_to_integer(L, 2);
    if (!gSmLuaConvertSuccess || target == NULL) { return 0; }
    mb64_e2e_request_focus(target, serial);
    return 0;
}

/**
 * mb64_e2e_clear_focus() -> nil
 *
 * Narrow E2E focus-release hook. Lua owns the `e2e-idle` control command; C
 * only clears engine focus state and restores object/Mario visibility.
 */
int smlua_func_mb64_e2e_clear_focus(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_clear_focus();
    return 0;
}

/**
 * mb64_e2e_release_focus_to_gameplay() -> nil
 *
 * Narrow E2E focus-release hook. Lua owns the `gameplay` control command; C
 * only reapplies the engine spawn/state release primitive for a short window.
 */
int smlua_func_mb64_e2e_release_focus_to_gameplay(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_release_focus_to_gameplay();
    return 0;
}

/**
 * mb64_e2e_start_traversal_nudge() -> nil
 *
 * Narrow E2E state-output hook. Lua owns command dispatch; C only owns the
 * transient offset because the state writer consumes it every frame.
 */
int smlua_func_mb64_e2e_start_traversal_nudge(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_traversal_nudge();
    return 0;
}

/**
 * mb64_e2e_start_death_respawn_probe() -> nil
 *
 * Narrow E2E death-respawn hook. Lua owns command dispatch; C only owns the
 * probe state machine because it already samples engine warp/death state.
 */
int smlua_func_mb64_e2e_start_death_respawn_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_death_respawn_probe();
    return 0;
}

/**
 * mb64_e2e_start_death_state_reset_probe() -> nil
 *
 * Narrow E2E death-state reset hook. Lua owns command dispatch; C only owns
 * the probe state machine because it mutates and samples engine death state.
 */
int smlua_func_mb64_e2e_start_death_state_reset_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_death_state_reset_probe();
    return 0;
}

/**
 * mb64_e2e_start_level_fresh_spawn_probe() -> nil
 *
 * Narrow E2E level-load hook. Lua owns command dispatch; C owns the transient
 * probe because it dirties Mario state, queues an MB64 reload, and samples the
 * post-load spawn condition.
 */
int smlua_func_mb64_e2e_start_level_fresh_spawn_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_level_fresh_spawn_probe();
    return 0;
}

/**
 * mb64_e2e_start_quicksand_death_probe() -> nil
 *
 * Narrow E2E quicksand hook. Lua owns command dispatch; C only owns the
 * authored-material sampler and Mario action probe.
 */
int smlua_func_mb64_e2e_start_quicksand_death_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_quicksand_death_probe();
    return 0;
}

/**
 * mb64_e2e_start_material_surfaces_probe() -> nil
 *
 * Narrow E2E material-surface hook. Lua owns command dispatch; C only owns the
 * terrain-surface audit over loaded MB64 collision.
 */
int smlua_func_mb64_e2e_start_material_surfaces_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_material_surfaces_probe();
    return 0;
}

/**
 * mb64_e2e_start_death_plane_probe() -> nil
 *
 * Narrow E2E death-plane hook. Lua owns command dispatch; C only owns the
 * engine action/warp sampler.
 */
int smlua_func_mb64_e2e_start_death_plane_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_death_plane_probe();
    return 0;
}

/**
 * mb64_e2e_start_death_bubble_probe() -> nil
 *
 * Narrow E2E death-bubble hook. Lua owns command dispatch; C only owns the
 * engine death-bubble sampler.
 */
int smlua_func_mb64_e2e_start_death_bubble_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_death_bubble_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_fence_ground_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_fence_ground_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_fence_barrier_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_fence_barrier_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_level_bounds_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_level_bounds_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_bars_vanish_cap_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_bars_vanish_cap_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_bottom_collision_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_bottom_collision_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_water_behavior_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_water_behavior_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_blue_coin_switch_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_blue_coin_switch_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_red_coin_star_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_red_coin_star_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_secret_star_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_secret_star_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_star_collection_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_star_collection_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_purple_switch_hidden_box_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_purple_switch_hidden_box_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_exclamation_box_content_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_exclamation_box_content_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_noteblock_bounce_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_noteblock_bounce_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_woodplat_collision_child_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_woodplat_collision_child_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_woodplat_water_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_woodplat_water_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_showrunner_child_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_showrunner_child_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_pole_climb_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_pole_climb_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_flat_seam_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_flat_seam_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_walk_off_cliff_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_walk_off_cliff_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_spire_spawn_back_cliff_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_spire_spawn_back_cliff_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_cliff_audit(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_cliff_audit();
    return 0;
}

int smlua_func_mb64_e2e_start_seam_audit(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 1)) { return 0; }
    s32 auditId = smlua_to_integer(L, 1);
    if (!gSmLuaConvertSuccess) { return 0; }
    mb64_e2e_start_seam_audit(auditId);
    return 0;
}

int smlua_func_mb64_e2e_start_spire_spawn_bridge_seam_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_spire_spawn_bridge_seam_probe();
    return 0;
}

int smlua_func_mb64_e2e_start_spire_spawn_bridge_seam_visual(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    mb64_e2e_start_spire_spawn_bridge_seam_visual();
    return 0;
}

/**
 * mb64_e2e_set_network_loading(active, version, downloadedBytes, totalBytes) -> nil
 *
 * Test-only status bridge used by the MB64 loader mod so the multiplayer E2E
 * can prove clients entered the host-level network loading path.
 */
int smlua_func_mb64_e2e_set_network_loading(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 4)) { return 0; }
    s32 active = smlua_to_integer(L, 1);
    s32 version = smlua_to_integer(L, 2);
    s32 downloadedBytes = smlua_to_integer(L, 3);
    s32 totalBytes = smlua_to_integer(L, 4);
    if (!gSmLuaConvertSuccess) { return 0; }
    mb64_e2e_set_network_loading(active, version,
                                 downloadedBytes < 0 ? 0u : (u32)downloadedBytes,
                                 totalBytes < 0 ? 0u : (u32)totalBytes);
    return 0;
}

/**
 * mb64_get_loaded_level_info() → table or nil
 *
 * Returns a Lua table with summary fields of the currently loaded level,
 * or nil if no level is loaded.
 * Fields: tile_count, object_count, theme, author, version
 */
int smlua_func_mb64_get_loaded_level_info(lua_State* L) {
    (void)L;
    if (gMb64Level == NULL) {
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);
    lua_pushinteger(L, gMb64Level->header.tile_count);
    lua_setfield(L, -2, "tile_count");
    lua_pushinteger(L, gMb64Level->header.object_count);
    lua_setfield(L, -2, "object_count");
    lua_pushinteger(L, gMb64Level->header.theme);
    lua_setfield(L, -2, "theme");
    lua_pushstring(L, gMb64Level->header.author);
    lua_setfield(L, -2, "author");
    lua_pushinteger(L, gMb64Level->header.version);
    lua_setfield(L, -2, "version");
    return 1;
}

#define MB64_PROBE_GRID_CENTRE 32
#define MB64_PROBE_TILE_SCALE 150.0f
#define MB64_PROBE_GRID_SIZE 64
#define MB64_PROBE_WALL_RADIUS 80.0f
#define MB64_PROBE_WALL_OFFSET_Y 60.0f
#define MB64_PROBE_AHEAD_COUNT 5

static const f32 sMb64ProbeAheadDistances[MB64_PROBE_AHEAD_COUNT] = { 45.0f, 90.0f, 135.0f, 190.0f, 260.0f };

static s32 mb64_probe_world_to_grid(f32 world) {
    return (s32)floorf((world / MB64_PROBE_TILE_SCALE) + (f32)MB64_PROBE_GRID_CENTRE);
}

static const mb64_tile_t *mb64_probe_tile_at(s32 gx, s32 gy, s32 gz) {
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    if ((u32)gx >= MB64_PROBE_GRID_SIZE || (u32)gy >= MB64_PROBE_GRID_SIZE || (u32)gz >= MB64_PROBE_GRID_SIZE) {
        return NULL;
    }
    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x == gx && tile->y == gy && tile->z == gz) {
            return tile;
        }
    }
    return NULL;
}

static const mb64_tile_t *mb64_probe_tile_for_floor(s32 gx, f32 floorY, s32 gz, s32 *outGridY) {
    const mb64_tile_t *best = NULL;
    f32 bestDelta = 1000000.0f;
    if (gMb64Level == NULL || gMb64Level->tiles == NULL) { return NULL; }
    if ((u32)gx >= MB64_PROBE_GRID_SIZE || (u32)gz >= MB64_PROBE_GRID_SIZE) { return NULL; }

    for (u32 i = 0; i < gMb64Level->header.tile_count; i++) {
        const mb64_tile_t *tile = &gMb64Level->tiles[i];
        if (tile->x != gx || tile->z != gz || !mb64_tile_has_collision(tile)) {
            continue;
        }
        const f32 tileBottomY = (f32)tile->y * MB64_PROBE_TILE_SCALE;
        const f32 tileTopY = (f32)(tile->y + 1) * MB64_PROBE_TILE_SCALE;
        f32 delta = fabsf(floorY - tileBottomY);
        const f32 topDelta = fabsf(floorY - tileTopY);
        if (topDelta < delta) {
            delta = topDelta;
        }
        if (best == NULL || delta < bestDelta) {
            best = tile;
            bestDelta = delta;
        }
    }

    if (best != NULL && outGridY != NULL) {
        *outGridY = best->y;
    }
    return best;
}

static void mb64_probe_push_surface(lua_State *L, const struct Surface *surface) {
    lua_newtable(L);
    if (surface == NULL) {
        return;
    }
    lua_pushinteger(L, surface->type);
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, surface->flags);
    lua_setfield(L, -2, "flags");
    lua_pushnumber(L, surface->normal.x);
    lua_setfield(L, -2, "nx");
    lua_pushnumber(L, surface->normal.y);
    lua_setfield(L, -2, "ny");
    lua_pushnumber(L, surface->normal.z);
    lua_setfield(L, -2, "nz");
    lua_pushinteger(L, surface->lowerY);
    lua_setfield(L, -2, "lowerY");
    lua_pushinteger(L, surface->upperY);
    lua_setfield(L, -2, "upperY");
    lua_pushinteger(L, surface->vertex1[0]);
    lua_setfield(L, -2, "v1x");
    lua_pushinteger(L, surface->vertex1[1]);
    lua_setfield(L, -2, "v1y");
    lua_pushinteger(L, surface->vertex1[2]);
    lua_setfield(L, -2, "v1z");
    lua_pushinteger(L, surface->vertex2[0]);
    lua_setfield(L, -2, "v2x");
    lua_pushinteger(L, surface->vertex2[1]);
    lua_setfield(L, -2, "v2y");
    lua_pushinteger(L, surface->vertex2[2]);
    lua_setfield(L, -2, "v2z");
    lua_pushinteger(L, surface->vertex3[0]);
    lua_setfield(L, -2, "v3x");
    lua_pushinteger(L, surface->vertex3[1]);
    lua_setfield(L, -2, "v3y");
    lua_pushinteger(L, surface->vertex3[2]);
    lua_setfield(L, -2, "v3z");
    lua_pushboolean(L, surface->object != NULL);
    lua_setfield(L, -2, "object");
}

static void mb64_probe_push_surface_array(lua_State *L, struct Surface **walls, s32 wallCount) {
    lua_newtable(L);
    for (s32 i = 0; i < wallCount && i < 4; i++) {
        mb64_probe_push_surface(L, walls[i]);
        lua_rawseti(L, -2, i + 1);
    }
}

static void mb64_probe_push_tile(lua_State *L, s32 gx, s32 gy, s32 gz) {
    const mb64_tile_t *tile = mb64_probe_tile_at(gx, gy, gz);
    lua_newtable(L);
    lua_pushinteger(L, gx);
    lua_setfield(L, -2, "x");
    lua_pushinteger(L, gy);
    lua_setfield(L, -2, "y");
    lua_pushinteger(L, gz);
    lua_setfield(L, -2, "z");
    if (tile == NULL) {
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "present");
        return;
    }
    lua_pushboolean(L, 1);
    lua_setfield(L, -2, "present");
    lua_pushinteger(L, tile->type);
    lua_setfield(L, -2, "type");
    lua_pushinteger(L, tile->mat);
    lua_setfield(L, -2, "mat");
    lua_pushinteger(L, tile->rot);
    lua_setfield(L, -2, "rot");
    lua_pushboolean(L, mb64_tile_has_collision(tile));
    lua_setfield(L, -2, "solid");
    if (gMb64Level != NULL) {
        lua_pushinteger(L, mb64_resolve_tile_material(gMb64Level, tile, TRUE));
        lua_setfield(L, -2, "resolvedMat");
    }
}

/**
 * mb64_get_collision_probe() -> table or nil
 *
 * Runtime-only MB64 field diagnostic for invisible collision reports. It
 * returns Mario position/action/input, the actual SM64 floor/wall query result,
 * and nearby MB64 tile ids/materials so screenshots contain enough state to
 * reproduce a bad collision without guessing.
 */
int smlua_func_mb64_get_collision_probe(lua_State* L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    if (gMb64Level == NULL || gMarioState == NULL) {
        lua_pushnil(L);
        return 1;
    }

    struct MarioState *m = gMarioState;
    struct Surface *floor = NULL;
    f32 floorY = find_floor(m->pos[0], m->pos[1] + 160.0f, m->pos[2], &floor);
    struct WallCollisionData wallData = { 0 };
    wallData.x = m->pos[0];
    wallData.y = m->pos[1];
    wallData.z = m->pos[2];
    wallData.offsetY = MB64_PROBE_WALL_OFFSET_Y;
    wallData.radius = MB64_PROBE_WALL_RADIUS;
    f32 beforeX = wallData.x;
    f32 beforeZ = wallData.z;
    s32 wallCount = find_wall_collisions(&wallData);
    struct Surface *aheadWalls[4] = { 0 };
    s32 aheadWallCount = 0;
    f32 aheadWallDistance = 0.0f;
    f32 aheadProbeX = m->pos[0];
    f32 aheadProbeY = m->pos[1];
    f32 aheadProbeZ = m->pos[2];
    f32 aheadWallPushX = 0.0f;
    f32 aheadWallPushZ = 0.0f;
    Vec3f blockerSource = { m->pos[0], m->pos[1] + MB64_PROBE_WALL_OFFSET_Y, m->pos[2] };
    Vec3f blockerClosest = { m->pos[0], m->pos[1] + MB64_PROBE_WALL_OFFSET_Y, m->pos[2] };
    f32 blockerHorizontalDistance = 0.0f;
    f32 blockerPlaneOffset = 0.0f;
    const s16 probeYaw = m->intendedMag > 1.0f ? m->intendedYaw : m->faceAngle[1];
    const f32 probeDirX = sins(probeYaw);
    const f32 probeDirZ = coss(probeYaw);
    for (s32 probeIndex = 0; probeIndex < MB64_PROBE_AHEAD_COUNT; probeIndex++) {
        const f32 distance = sMb64ProbeAheadDistances[probeIndex];
        struct WallCollisionData aheadData = { 0 };
        aheadData.x = m->pos[0] + probeDirX * distance;
        aheadData.y = m->pos[1];
        aheadData.z = m->pos[2] + probeDirZ * distance;
        aheadData.offsetY = MB64_PROBE_WALL_OFFSET_Y;
        aheadData.radius = MB64_PROBE_WALL_RADIUS;
        const f32 aheadBeforeX = aheadData.x;
        const f32 aheadBeforeZ = aheadData.z;
        const s32 probeWallCount = find_wall_collisions(&aheadData);
        const f32 probePushX = aheadData.x - aheadBeforeX;
        const f32 probePushZ = aheadData.z - aheadBeforeZ;
        if (probeWallCount > 0 || fabsf(probePushX) + fabsf(probePushZ) > 0.5f) {
            aheadWallCount = probeWallCount;
            aheadWallDistance = distance;
            aheadProbeX = aheadBeforeX;
            aheadProbeY = aheadData.y;
            aheadProbeZ = aheadBeforeZ;
            aheadWallPushX = probePushX;
            aheadWallPushZ = probePushZ;
            for (s32 i = 0; i < probeWallCount && i < 4; i++) {
                aheadWalls[i] = aheadData.walls[i];
            }
            break;
        }
    }

    s16 spawnGridX = -1;
    s16 spawnGridY = -1;
    s16 spawnGridZ = -1;
    mb64_collision_last_spawn_grid(&spawnGridX, &spawnGridY, &spawnGridZ);

    const s32 gridX = mb64_probe_world_to_grid(m->pos[0]);
    s32 gridY = (s32)floorf(floorY / MB64_PROBE_TILE_SCALE);
    const s32 gridZ = mb64_probe_world_to_grid(m->pos[2]);
    const mb64_tile_t *tile = mb64_probe_tile_for_floor(gridX, floorY, gridZ, &gridY);
    const struct Surface *blocker = wallCount > 0 ? wallData.walls[0] : aheadWalls[0];
    if (blocker != NULL) {
        blockerSource[0] = wallCount > 0 ? beforeX : aheadProbeX;
        blockerSource[1] = (wallCount > 0 ? m->pos[1] : aheadProbeY) + MB64_PROBE_WALL_OFFSET_Y;
        blockerSource[2] = wallCount > 0 ? beforeZ : aheadProbeZ;
        closest_point_to_triangle((struct Surface *)blocker, blockerSource, blockerClosest);
        const f32 dx = blockerSource[0] - blockerClosest[0];
        const f32 dz = blockerSource[2] - blockerClosest[2];
        blockerHorizontalDistance = sqrtf(dx * dx + dz * dz);
        blockerPlaneOffset = blocker->normal.x * blockerSource[0]
            + blocker->normal.y * blockerSource[1]
            + blocker->normal.z * blockerSource[2]
            + blocker->originOffset;
    }
    if (wallCount > 0 || aheadWallCount > 0) {
        static s32 sLastMb64CollisionProbeLogFrame = -10000;
        static char sLastMb64CollisionProbeSignature[160] = { 0 };
        char signature[160] = { 0 };
        snprintf(signature, sizeof(signature), "%d:%d:%d:%d:%d:%.0f:%p",
                 gridX, gridY, gridZ, wallCount, aheadWallCount, (double)aheadWallDistance, (const void *)blocker);
        if (strncmp(signature, sLastMb64CollisionProbeSignature, sizeof(sLastMb64CollisionProbeSignature)) != 0 ||
            gGlobalTimer - sLastMb64CollisionProbeLogFrame >= 15) {
            snprintf(sLastMb64CollisionProbeSignature, sizeof(sLastMb64CollisionProbeSignature), "%s", signature);
            sLastMb64CollisionProbeLogFrame = gGlobalTimer;
            printf("[MB64_COLLISION_PROBE] frame=%d pos=(%.1f,%.1f,%.1f) grid=(%d,%d,%d) tile=(present=%d type=%d mat=%d rot=%d solid=%d) floor=(present=%d y=%.1f type=%d n=%.3f,%.3f,%.3f) walls=%d ahead=(walls=%d dist=%.1f probe=%.1f,%.1f,%.1f push=%.1f,%.1f yaw=%d dir=%.3f,%.3f) blocker=(present=%d type=%d obj=%d n=%.3f,%.3f,%.3f source=%.1f,%.1f,%.1f closest=%.1f,%.1f,%.1f gap=%.1f plane=%.1f v1=%d,%d,%d v2=%d,%d,%d v3=%d,%d,%d) push=(%.1f,%.1f)\n",
                   gGlobalTimer,
                   (double)m->pos[0], (double)m->pos[1], (double)m->pos[2],
                   gridX, gridY, gridZ,
                   tile != NULL ? 1 : 0,
                   tile != NULL ? tile->type : -1,
                   tile != NULL ? mb64_resolve_tile_material(gMb64Level, tile, TRUE) : -1,
                   tile != NULL ? tile->rot : -1,
                   tile != NULL && mb64_tile_has_collision(tile) ? 1 : 0,
                   floor != NULL ? 1 : 0,
                   (double)floorY,
                   floor != NULL ? floor->type : -1,
                   floor != NULL ? (double)floor->normal.x : 0.0,
                   floor != NULL ? (double)floor->normal.y : 0.0,
                   floor != NULL ? (double)floor->normal.z : 0.0,
                   wallCount,
                   aheadWallCount,
                   (double)aheadWallDistance,
                   (double)aheadProbeX, (double)aheadProbeY, (double)aheadProbeZ,
                   (double)aheadWallPushX, (double)aheadWallPushZ,
                   probeYaw,
                   (double)probeDirX, (double)probeDirZ,
                   blocker != NULL ? 1 : 0,
                   blocker != NULL ? blocker->type : -1,
                   blocker != NULL && blocker->object != NULL ? 1 : 0,
                   blocker != NULL ? (double)blocker->normal.x : 0.0,
                   blocker != NULL ? (double)blocker->normal.y : 0.0,
                   blocker != NULL ? (double)blocker->normal.z : 0.0,
                   (double)blockerSource[0],
                   (double)blockerSource[1],
                   (double)blockerSource[2],
                   (double)blockerClosest[0],
                   (double)blockerClosest[1],
                   (double)blockerClosest[2],
                   (double)blockerHorizontalDistance,
                   (double)blockerPlaneOffset,
                   blocker != NULL ? blocker->vertex1[0] : 0,
                   blocker != NULL ? blocker->vertex1[1] : 0,
                   blocker != NULL ? blocker->vertex1[2] : 0,
                   blocker != NULL ? blocker->vertex2[0] : 0,
                   blocker != NULL ? blocker->vertex2[1] : 0,
                   blocker != NULL ? blocker->vertex2[2] : 0,
                   blocker != NULL ? blocker->vertex3[0] : 0,
                   blocker != NULL ? blocker->vertex3[1] : 0,
                   blocker != NULL ? blocker->vertex3[2] : 0,
                   (double)(wallData.x - beforeX),
                   (double)(wallData.z - beforeZ));
            fflush(stdout);
        }
    }

    lua_newtable(L);
    lua_pushinteger(L, gGlobalTimer);
    lua_setfield(L, -2, "frame");
    lua_pushnumber(L, m->pos[0]);
    lua_setfield(L, -2, "x");
    lua_pushnumber(L, m->pos[1]);
    lua_setfield(L, -2, "y");
    lua_pushnumber(L, m->pos[2]);
    lua_setfield(L, -2, "z");
    lua_pushinteger(L, m->action);
    lua_setfield(L, -2, "action");
    lua_pushnumber(L, m->forwardVel);
    lua_setfield(L, -2, "forwardVel");
    lua_pushnumber(L, m->intendedMag);
    lua_setfield(L, -2, "intendedMag");
    lua_pushinteger(L, m->intendedYaw);
    lua_setfield(L, -2, "intendedYaw");
    lua_pushinteger(L, m->faceAngle[1]);
    lua_setfield(L, -2, "faceYaw");
    lua_pushinteger(L, probeYaw);
    lua_setfield(L, -2, "probeYaw");
    lua_pushnumber(L, probeDirX);
    lua_setfield(L, -2, "probeDirX");
    lua_pushnumber(L, probeDirZ);
    lua_setfield(L, -2, "probeDirZ");
    lua_pushnumber(L, floorY);
    lua_setfield(L, -2, "floorY");
    lua_pushboolean(L, floor != NULL);
    lua_setfield(L, -2, "hasFloor");
    lua_pushinteger(L, wallCount);
    lua_setfield(L, -2, "wallCount");
    lua_pushnumber(L, wallData.x - beforeX);
    lua_setfield(L, -2, "wallPushX");
    lua_pushnumber(L, wallData.z - beforeZ);
    lua_setfield(L, -2, "wallPushZ");
    lua_pushinteger(L, aheadWallCount);
    lua_setfield(L, -2, "aheadWallCount");
    lua_pushnumber(L, aheadWallDistance);
    lua_setfield(L, -2, "aheadWallDistance");
    lua_pushnumber(L, aheadProbeX);
    lua_setfield(L, -2, "aheadProbeX");
    lua_pushnumber(L, aheadProbeY);
    lua_setfield(L, -2, "aheadProbeY");
    lua_pushnumber(L, aheadProbeZ);
    lua_setfield(L, -2, "aheadProbeZ");
    lua_pushnumber(L, aheadWallPushX);
    lua_setfield(L, -2, "aheadWallPushX");
    lua_pushnumber(L, aheadWallPushZ);
    lua_setfield(L, -2, "aheadWallPushZ");
    lua_pushnumber(L, blockerSource[0]);
    lua_setfield(L, -2, "blockerSourceX");
    lua_pushnumber(L, blockerSource[1]);
    lua_setfield(L, -2, "blockerSourceY");
    lua_pushnumber(L, blockerSource[2]);
    lua_setfield(L, -2, "blockerSourceZ");
    lua_pushnumber(L, blockerClosest[0]);
    lua_setfield(L, -2, "blockerClosestX");
    lua_pushnumber(L, blockerClosest[1]);
    lua_setfield(L, -2, "blockerClosestY");
    lua_pushnumber(L, blockerClosest[2]);
    lua_setfield(L, -2, "blockerClosestZ");
    lua_pushnumber(L, blockerHorizontalDistance);
    lua_setfield(L, -2, "blockerGap");
    lua_pushnumber(L, blockerPlaneOffset);
    lua_setfield(L, -2, "blockerPlaneOffset");
    lua_pushinteger(L, gridX);
    lua_setfield(L, -2, "gridX");
    lua_pushinteger(L, gridY);
    lua_setfield(L, -2, "gridY");
    lua_pushinteger(L, gridZ);
    lua_setfield(L, -2, "gridZ");
    lua_pushinteger(L, spawnGridX);
    lua_setfield(L, -2, "spawnGridX");
    lua_pushinteger(L, spawnGridY);
    lua_setfield(L, -2, "spawnGridY");
    lua_pushinteger(L, spawnGridZ);
    lua_setfield(L, -2, "spawnGridZ");

    if (tile != NULL) {
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, "tilePresent");
        lua_pushinteger(L, tile->type);
        lua_setfield(L, -2, "tileType");
        lua_pushinteger(L, tile->mat);
        lua_setfield(L, -2, "tileMat");
        lua_pushinteger(L, tile->rot);
        lua_setfield(L, -2, "tileRot");
        lua_pushboolean(L, mb64_tile_has_collision(tile));
        lua_setfield(L, -2, "tileSolid");
        lua_pushinteger(L, mb64_resolve_tile_material(gMb64Level, tile, TRUE));
        lua_setfield(L, -2, "tileResolvedMat");
    } else {
        lua_pushboolean(L, 0);
        lua_setfield(L, -2, "tilePresent");
    }

    mb64_probe_push_surface(L, floor);
    lua_setfield(L, -2, "floor");

    mb64_probe_push_surface_array(L, wallData.walls, wallCount);
    lua_setfield(L, -2, "walls");

    mb64_probe_push_surface_array(L, aheadWalls, aheadWallCount);
    lua_setfield(L, -2, "aheadWalls");

    lua_newtable(L);
    s32 outIndex = 1;
    for (s32 dz = -2; dz <= 2; dz++) {
        for (s32 dx = -2; dx <= 2; dx++) {
            mb64_probe_push_tile(L, gridX + dx, gridY, gridZ + dz);
            lua_rawseti(L, -2, outIndex++);
        }
    }
    lua_setfield(L, -2, "tiles");
    return 1;
}

  //////////
 // bind //
//////////

void smlua_bind_functions(void) {
    lua_State* L = gLuaState;

    // misc
    smlua_bind_function(L, "table_copy", smlua_func_table_copy);
    smlua_bind_function(L, "table_deepcopy", smlua_func_table_deepcopy);
    smlua_bind_function(L, "init_mario_after_warp", smlua_func_init_mario_after_warp);
    smlua_bind_function(L, "network_init_object", smlua_func_network_init_object);
    smlua_bind_function(L, "network_send_object", smlua_func_network_send_object);
    smlua_bind_function(L, "reset_level", smlua_func_reset_level);
    smlua_bind_function(L, "network_send", smlua_func_network_send);
    smlua_bind_function(L, "network_send_to", smlua_func_network_send_to);
    smlua_bind_function(L, "network_send_bytestring", smlua_func_network_send_bytestring);
    smlua_bind_function(L, "network_send_bytestring_to", smlua_func_network_send_bytestring_to);
    smlua_bind_function(L, "set_exclamation_box_contents", smlua_func_set_exclamation_box_contents);
    smlua_bind_function(L, "get_exclamation_box_contents", smlua_func_get_exclamation_box_contents);
    smlua_bind_function(L, "get_texture_info", smlua_func_get_texture_info);
    smlua_bind_function(L, "texture_override_set", smlua_func_texture_override_set);
    smlua_bind_function(L, "texture_override_reset", smlua_func_texture_override_reset);
    smlua_bind_function(L, "level_script_parse", smlua_func_level_script_parse);
    smlua_bind_function(L, "smlua_anim_util_register_animation", smlua_func_smlua_anim_util_register_animation);
    smlua_bind_function(L, "log_to_console", smlua_func_log_to_console);
    smlua_bind_function(L, "add_scroll_target", smlua_func_add_scroll_target);
    smlua_bind_function(L, "collision_find_surface_on_ray", smlua_func_collision_find_surface_on_ray);
    smlua_bind_function(L, "cast_graph_node", smlua_func_cast_graph_node);
    smlua_bind_function(L, "get_uncolored_string", smlua_func_get_uncolored_string);
    smlua_bind_function(L, "gfx_set_command", smlua_func_gfx_set_command);

    // mb64 loader
    smlua_bind_function(L, "mb64_load_file", smlua_func_mb64_load_file);
    smlua_bind_function(L, "mb64_request_load_file", smlua_func_mb64_request_load_file);
    smlua_bind_function(L, "mb64_load_host_synced_file", smlua_func_mb64_load_host_synced_file);
    smlua_bind_function(L, "mb64_request_host_synced_load_file", smlua_func_mb64_request_host_synced_load_file);
    smlua_bind_function(L, "mb64_get_env", smlua_func_mb64_get_env);
    smlua_bind_function(L, "mb64_active_mod_file_path", smlua_func_mb64_active_mod_file_path);
    smlua_bind_function(L, "mb64_list_levels", smlua_func_mb64_list_levels);
    smlua_bind_function(L, "mb64_level_file_info", smlua_func_mb64_level_file_info);
    smlua_bind_function(L, "mb64_level_read_chunk", smlua_func_mb64_level_read_chunk);
    smlua_bind_function(L, "mb64_level_cache_path", smlua_func_mb64_level_cache_path);
    smlua_bind_function(L, "mb64_level_write_chunk", smlua_func_mb64_level_write_chunk);
    smlua_bind_function(L, "mb64_e2e_mark_selector_visible", smlua_func_mb64_e2e_mark_selector_visible);
    smlua_bind_function(L, "mb64_open_active_mod_menu", smlua_func_mb64_open_active_mod_menu);
    smlua_bind_function(L, "mb64_e2e_open_active_mod_menu", smlua_func_mb64_e2e_open_active_mod_menu);
    smlua_bind_function(L, "mb64_close_active_menu", smlua_func_mb64_close_active_menu);
    smlua_bind_function(L, "mb64_e2e_read_command", smlua_func_mb64_e2e_read_command);
    smlua_bind_function(L, "mb64_e2e_read_focus_file", smlua_func_mb64_e2e_read_focus_file);
    smlua_bind_function(L, "mb64_e2e_request_focus", smlua_func_mb64_e2e_request_focus);
    smlua_bind_function(L, "mb64_e2e_clear_focus", smlua_func_mb64_e2e_clear_focus);
    smlua_bind_function(L, "mb64_e2e_release_focus_to_gameplay", smlua_func_mb64_e2e_release_focus_to_gameplay);
    smlua_bind_function(L, "mb64_e2e_start_traversal_nudge", smlua_func_mb64_e2e_start_traversal_nudge);
    smlua_bind_function(L, "mb64_e2e_start_death_respawn_probe", smlua_func_mb64_e2e_start_death_respawn_probe);
    smlua_bind_function(L, "mb64_e2e_start_death_state_reset_probe", smlua_func_mb64_e2e_start_death_state_reset_probe);
    smlua_bind_function(L, "mb64_e2e_start_level_fresh_spawn_probe", smlua_func_mb64_e2e_start_level_fresh_spawn_probe);
    smlua_bind_function(L, "mb64_e2e_start_quicksand_death_probe", smlua_func_mb64_e2e_start_quicksand_death_probe);
    smlua_bind_function(L, "mb64_e2e_start_material_surfaces_probe", smlua_func_mb64_e2e_start_material_surfaces_probe);
    smlua_bind_function(L, "mb64_e2e_start_death_plane_probe", smlua_func_mb64_e2e_start_death_plane_probe);
    smlua_bind_function(L, "mb64_e2e_start_death_bubble_probe", smlua_func_mb64_e2e_start_death_bubble_probe);
    smlua_bind_function(L, "mb64_e2e_start_fence_ground_probe", smlua_func_mb64_e2e_start_fence_ground_probe);
    smlua_bind_function(L, "mb64_e2e_start_fence_barrier_probe", smlua_func_mb64_e2e_start_fence_barrier_probe);
    smlua_bind_function(L, "mb64_e2e_start_level_bounds_probe", smlua_func_mb64_e2e_start_level_bounds_probe);
    smlua_bind_function(L, "mb64_e2e_start_bars_vanish_cap_probe", smlua_func_mb64_e2e_start_bars_vanish_cap_probe);
    smlua_bind_function(L, "mb64_e2e_start_bottom_collision_probe", smlua_func_mb64_e2e_start_bottom_collision_probe);
    smlua_bind_function(L, "mb64_e2e_start_water_behavior_probe", smlua_func_mb64_e2e_start_water_behavior_probe);
    smlua_bind_function(L, "mb64_e2e_start_blue_coin_switch_probe", smlua_func_mb64_e2e_start_blue_coin_switch_probe);
    smlua_bind_function(L, "mb64_e2e_start_red_coin_star_probe", smlua_func_mb64_e2e_start_red_coin_star_probe);
    smlua_bind_function(L, "mb64_e2e_start_secret_star_probe", smlua_func_mb64_e2e_start_secret_star_probe);
    smlua_bind_function(L, "mb64_e2e_start_star_collection_probe", smlua_func_mb64_e2e_start_star_collection_probe);
    smlua_bind_function(L, "mb64_e2e_start_purple_switch_hidden_box_probe", smlua_func_mb64_e2e_start_purple_switch_hidden_box_probe);
    smlua_bind_function(L, "mb64_e2e_start_exclamation_box_content_probe", smlua_func_mb64_e2e_start_exclamation_box_content_probe);
    smlua_bind_function(L, "mb64_e2e_start_noteblock_bounce_probe", smlua_func_mb64_e2e_start_noteblock_bounce_probe);
    smlua_bind_function(L, "mb64_e2e_start_woodplat_collision_child_probe", smlua_func_mb64_e2e_start_woodplat_collision_child_probe);
    smlua_bind_function(L, "mb64_e2e_start_woodplat_water_probe", smlua_func_mb64_e2e_start_woodplat_water_probe);
    smlua_bind_function(L, "mb64_e2e_start_showrunner_child_probe", smlua_func_mb64_e2e_start_showrunner_child_probe);
    smlua_bind_function(L, "mb64_e2e_start_pole_climb_probe", smlua_func_mb64_e2e_start_pole_climb_probe);
    smlua_bind_function(L, "mb64_e2e_start_flat_seam_probe", smlua_func_mb64_e2e_start_flat_seam_probe);
    smlua_bind_function(L, "mb64_e2e_start_walk_off_cliff_probe", smlua_func_mb64_e2e_start_walk_off_cliff_probe);
    smlua_bind_function(L, "mb64_e2e_start_spire_spawn_back_cliff_probe", smlua_func_mb64_e2e_start_spire_spawn_back_cliff_probe);
    smlua_bind_function(L, "mb64_e2e_start_cliff_audit", smlua_func_mb64_e2e_start_cliff_audit);
    smlua_bind_function(L, "mb64_e2e_start_seam_audit", smlua_func_mb64_e2e_start_seam_audit);
    smlua_bind_function(L, "mb64_e2e_start_spire_spawn_bridge_seam_probe", smlua_func_mb64_e2e_start_spire_spawn_bridge_seam_probe);
    smlua_bind_function(L, "mb64_e2e_start_spire_spawn_bridge_seam_visual", smlua_func_mb64_e2e_start_spire_spawn_bridge_seam_visual);
    smlua_bind_function(L, "mb64_e2e_set_network_loading", smlua_func_mb64_e2e_set_network_loading);
    smlua_bind_function(L, "mb64_get_loaded_level_info", smlua_func_mb64_get_loaded_level_info);
    smlua_bind_function(L, "mb64_get_collision_probe", smlua_func_mb64_get_collision_probe);
}
