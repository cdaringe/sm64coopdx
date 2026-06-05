-- name: MB64 Level Loader
-- description: Load Mario Builder 64 (.mb64) levels into sm64coopdx.\nUse the in-game selector or the mod menu to choose a level. For automated runs, set MB64_LEVEL or MB64_LEVEL_PATH before enabling this mod.\nThe loaded level data is available to other mods via mb64_get_loaded_info().

local MB64_EXTERNAL_LEVEL_DIR = "../../../assets"
local MB64_DEFAULT_PATH = "../../../assets/Gargamel's Getaway.mb64"
local MB64_PACKAGED_LEVEL_DIR = "levels"
local MB64_PACKAGED_LEVEL_PATH = "levels/e2e.mb64"
local MB64_SEQ_SKYLOFT = 0x6B
local MB64_SEQ_BANK_CUSTOM = 0x25
local MB64_SEQ_VOLUME_SKYLOFT = 70

local function packaged_level_path()
    if mb64_active_mod_file_path ~= nil then
        local path = mb64_active_mod_file_path(MB64_PACKAGED_LEVEL_PATH)
        if path ~= nil then return path end
    end
    if get_active_mod == nil then return nil end
    local mod = get_active_mod()
    if mod == nil or mod.basePath == nil then return nil end
    return mod.basePath .. "/" .. MB64_PACKAGED_LEVEL_PATH
end

local function packaged_level_dir()
    if mb64_active_mod_file_path ~= nil then
        local path = mb64_active_mod_file_path(MB64_PACKAGED_LEVEL_PATH)
        if path ~= nil then return (path:gsub("/[^/]+$", "")) end
    end
    if get_active_mod == nil then return nil end
    local mod = get_active_mod()
    if mod == nil or mod.basePath == nil then return nil end
    return mod.basePath .. "/" .. MB64_PACKAGED_LEVEL_DIR
end

local gEnvLevelPath = mb64_get_env("MB64_LEVEL_PATH") or mb64_get_env("MB64_LEVEL")
local gPreferredLevelPath = mb64_get_env("MB64_LEVEL_SELECT_PATH")
local gPreferredLevelName = mb64_get_env("MB64_LEVEL_SELECT_NAME")
local gLevelDir = mb64_get_env("MB64_LEVEL_DIR") or packaged_level_dir() or MB64_EXTERNAL_LEVEL_DIR
local gE2eCommandFile = mb64_get_env("MB64_E2E_COMMAND_FILE")
local gPackagedLevelPath = nil
local gPackagedAutoload = mb64_get_env("MB64_E2E_PACKAGED_AUTOLOAD") ~= nil
local gShouldAutoLoad = gEnvLevelPath ~= nil
local gSelectorAutoPlay = mb64_get_env("MB64_E2E_LEVEL_SELECTOR_AUTOPLAY") ~= nil
local gE2eGodMode = mb64_get_env("MB64_E2E_GOD_MODE") ~= nil
local gE2eHudEnabled = mb64_get_env("MB64_E2E_BUILD_ID") ~= nil
    or mb64_get_env("MB64_E2E_TEST_LABEL_FILE") ~= nil
    or mb64_get_env("MB64_E2E_STATE_FILE") ~= nil
    or mb64_get_env("MB64_E2E_FOCUS_OBJECTS") ~= nil
local gShowDebugHud = mb64_get_env("MB64_DEBUG_HUD") == "1" or gE2eHudEnabled
local gCollisionDebug = mb64_get_env("MB64_COLLISION_DEBUG") == "1"
local gRespawnInMb64Level = true
local gDeathOpensSelector = false
local gDeathPendingFrames = 0
local gDeathPendingMode = nil
local gLastCollisionDebugLogFrame = -9999

local gLevels = {}
local gSelectedIndex = 1
local gCurrentPath = gEnvLevelPath or gPackagedLevelPath or MB64_DEFAULT_PATH
local gLoadStatus = "not loaded"
local gLevelInfo = nil
local gQueuedPath = nil
local gQueuedFrame = 0
local gSelectorOpen = not gShouldAutoLoad
local gFrameCount = 0
local gSelectorOpenedFrame = 0
local gLastE2eCommand = ""
local HUD_STATUS_X = 4
local HUD_STATUS_Y = 72
local HUD_SUMMARY_Y = 91
local HUD_STATUS_SCALE = 0.34
local HUD_SUMMARY_SCALE = 0.25
local HUD_STATUS_BG_HEIGHT = 18
local HUD_SUMMARY_BG_HEIGHT = 16
local COLLISION_HUD_X = 4
local COLLISION_HUD_Y = 108
local COLLISION_HUD_SCALE = 0.25
local COLLISION_HUD_LINE_H = 7
local COLLISION_HUD_PAD = 3
local COLLISION_RADAR_X = 253
local COLLISION_RADAR_Y = 122
local COLLISION_RADAR_CELL = 11

local function register_mb64_music()
    if smlua_audio_utils_replace_sequence == nil then return end
    -- Gargamel's Getaway requests Skyloft (Skyward Sword) by MB64 music index.
    smlua_audio_utils_replace_sequence(MB64_SEQ_SKYLOFT, MB64_SEQ_BANK_CUSTOM, MB64_SEQ_VOLUME_SKYLOFT, "6B_ss_skyloft")
end

local function register_mb64_box_contents()
    if set_exclamation_box_contents == nil then return end
    set_exclamation_box_contents({
        { id = 0, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_WING_CAP, behavior = id_bhvWingCap },
        { id = 1, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_METAL_CAP, behavior = id_bhvMetalCap },
        { id = 2, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_CAP, behavior = id_bhvVanishCap },
        { id = 3, unused = 0, firstByte = 0, model = E_MODEL_KOOPA_SHELL, behavior = id_bhvKoopaShell },
        { id = 4, unused = 0, firstByte = 0, model = E_MODEL_YELLOW_COIN, behavior = id_bhvSingleCoinGetsSpawned },
        { id = 5, unused = 0, firstByte = 0, model = E_MODEL_NONE, behavior = id_bhvThreeCoinsSpawn },
        { id = 6, unused = 0, firstByte = 0, model = E_MODEL_NONE, behavior = id_bhvTenCoinsSpawn },
    })
end

local function basename(path)
    return (path:gsub("\\", "/"):match("([^/]+)$") or path)
end

local function hud_text(text)
    text = tostring(text or ""):upper()
    text = text:gsub("[^A-Z0-9 ]", " ")
    text = text:gsub("%s+", " "):gsub("^%s+", ""):gsub("%s+$", "")
    return text
end

local function level_label(level)
    local name = level.name or basename(level.path)
    return (name:gsub("%.mb64$", ""))
end

local function refresh_levels()
    gLevels = mb64_list_levels(gLevelDir)
    table.sort(gLevels, function(a, b) return (a.name or "") < (b.name or "") end)
    if #gLevels == 0 then
        gLevels = {
            { name = basename(MB64_DEFAULT_PATH), path = MB64_DEFAULT_PATH },
        }
    end
    if gSelectedIndex < 1 then gSelectedIndex = 1 end
    if gSelectedIndex > #gLevels then gSelectedIndex = #gLevels end
    if gPreferredLevelPath ~= nil or gPreferredLevelName ~= nil then
        for i = 1, #gLevels do
            local level = gLevels[i]
            if level.path == gPreferredLevelPath
                or level.name == gPreferredLevelName
                or level_label(level) == gPreferredLevelName then
                gSelectedIndex = i
                break
            end
        end
    end
    if gEnvLevelPath == nil and gLevels[gSelectedIndex] ~= nil then
        gCurrentPath = gLevels[gSelectedIndex].path
    end
end

local function open_selector()
    refresh_levels()
    gSelectorOpen = true
    gSelectorOpenedFrame = gFrameCount
end

local function selected_level()
    return gLevels[gSelectedIndex]
end

local function select_delta(delta)
    if #gLevels == 0 then return end
    gSelectedIndex = gSelectedIndex + delta
    if gSelectedIndex < 1 then gSelectedIndex = #gLevels end
    if gSelectedIndex > #gLevels then gSelectedIndex = 1 end
    local level = selected_level()
    if level ~= nil then
        gCurrentPath = level.path
        gLoadStatus = "selected " .. level_label(level)
    end
end

local function do_load()
    local ok = mb64_load_file(gCurrentPath)
    if ok then
        gLevelInfo = mb64_get_loaded_info()
        gLoadStatus = "loaded " .. basename(gCurrentPath)
        gQueuedPath = nil
        gSelectorOpen = false
        log_to_console("[MB64] Loaded: " .. gCurrentPath, CONSOLE_MESSAGE_INFO)
    else
        gLevelInfo = nil
        gLoadStatus = "FAILED " .. basename(gCurrentPath)
        gSelectorOpen = true
        log_to_console("[MB64] FAILED to load: " .. gCurrentPath, CONSOLE_MESSAGE_ERROR)
    end
end

local function load_selected()
    local level = selected_level()
    if level ~= nil then
        gCurrentPath = level.path
    end
    do_load()
end

refresh_levels()

hook_mod_menu_inputbox("Level directory", gLevelDir, 256, function(newDir)
    gLevelDir = newDir
    refresh_levels()
end)

hook_mod_menu_inputbox("Level path", gCurrentPath, 256, function(newPath)
    gCurrentPath = newPath
end)

hook_mod_menu_button("Previous MB64 level", function()
    select_delta(-1)
end)

hook_mod_menu_button("Next MB64 level", function()
    select_delta(1)
end)

hook_mod_menu_button("Load selected MB64 level", function()
    load_selected()
end)

hook_mod_menu_button("Open MB64 selector", function()
    open_selector()
end)

hook_mod_menu_checkbox("Show MB64 debug HUD", gShowDebugHud, function(_, value)
    gShowDebugHud = value
end)

hook_mod_menu_checkbox("Show MB64 collision probe", gCollisionDebug, function(_, value)
    gCollisionDebug = value
end)

hook_mod_menu_checkbox("Respawn inside MB64 level", gRespawnInMb64Level, function(_, value)
    gRespawnInMb64Level = value
end)

hook_mod_menu_checkbox("Death opens level selector", gDeathOpensSelector, function(_, value)
    gDeathOpensSelector = value
end)

local function on_mods_loaded()
    register_mb64_music()
    register_mb64_box_contents()
    if gPackagedLevelPath == nil then
        gPackagedLevelPath = packaged_level_path()
    end
    if mb64_get_env("MB64_LEVEL_DIR") == nil then
        gLevelDir = packaged_level_dir() or MB64_EXTERNAL_LEVEL_DIR
        refresh_levels()
    end
    if gPackagedAutoload and gEnvLevelPath == nil and gPackagedLevelPath ~= nil then
        gCurrentPath = gPackagedLevelPath
        gShouldAutoLoad = true
    end
    if gE2eGodMode and gPlayerSyncTable[0] ~= nil then
        gPlayerSyncTable[0].godMode = true
        gPlayerSyncTable[0].infiniteLives = true
        log_to_console("[MB64_E2E] enabled Cheats godMode/infiniteLives", CONSOLE_MESSAGE_INFO)
    end
    if gShouldAutoLoad then
        do_load()
    end
end
hook_event(HOOK_ON_MODS_LOADED, on_mods_loaded)

local function queue_death_recovery(mode)
    gDeathPendingMode = mode
    gDeathPendingFrames = 2
end

local function on_death(m)
    if m == nil or m.playerIndex ~= 0 or gLevelInfo == nil then return true end
    if gDeathOpensSelector then
        queue_death_recovery("selector")
    elseif gRespawnInMb64Level then
        queue_death_recovery("respawn")
    else
        return true
    end
    return false
end
hook_event(HOOK_ON_DEATH, on_death)

local function recover_from_death()
    if gDeathPendingFrames <= 0 then return end
    gDeathPendingFrames = gDeathPendingFrames - 1
    if gDeathPendingFrames > 0 then return end

    local m = gMarioStates[0]
    if m ~= nil then
        m.health = 0x880
        m.numLives = math.max(m.numLives, 1)
    end

    if gDeathPendingMode == "selector" then
        gShouldAutoLoad = false
        gSelectorOpen = true
        gSelectorOpenedFrame = gFrameCount
        warp_to_level(LEVEL_BOB, 1, 0)
    elseif gDeathPendingMode == "respawn" then
        do_load()
    end
    gDeathPendingMode = nil
end
hook_event(HOOK_UPDATE, recover_from_death)

local function keep_e2e_cheats_enabled()
    if not gE2eGodMode or gPlayerSyncTable[0] == nil then return end
    gPlayerSyncTable[0].godMode = true
    gPlayerSyncTable[0].infiniteLives = true
end
hook_event(HOOK_UPDATE, keep_e2e_cheats_enabled)

local function update_selector()
    gFrameCount = gFrameCount + 1
    if gE2eCommandFile ~= nil and mb64_e2e_read_command ~= nil then
        local command = mb64_e2e_read_command()
        if command ~= nil then
            command = command:gsub("^%s+", ""):gsub("%s+$", "")
            if command ~= "" and command ~= gLastE2eCommand then
                gLastE2eCommand = command
                local path = command:match("^load:(.+)$")
                if path ~= nil and path ~= "" then
                    gCurrentPath = path
                    if mb64_request_load_file ~= nil then
                        local ok = mb64_request_load_file(gCurrentPath)
                        if ok then
                            gLoadStatus = "queued " .. basename(gCurrentPath)
                            gQueuedPath = gCurrentPath
                            gQueuedFrame = gFrameCount
                            gSelectorOpen = false
                        else
                            gLoadStatus = "FAILED " .. basename(gCurrentPath)
                            gSelectorOpen = true
                        end
                    else
                        do_load()
                    end
                elseif command == "selector" then
                    open_selector()
                end
            end
        end
    end
    if not gSelectorOpen then return end

    if (djui_hud_get_mouse_buttons_pressed() & L_MOUSE_BUTTON) ~= 0 then
        load_selected()
        return
    end

    local m = gMarioStates[0]
    if m ~= nil then
        if (m.controller.buttonPressed & U_JPAD) ~= 0 then
            select_delta(-1)
        elseif (m.controller.buttonPressed & D_JPAD) ~= 0 then
            select_delta(1)
        elseif (m.controller.buttonPressed & A_BUTTON) ~= 0
            or (m.controller.buttonPressed & START_BUTTON) ~= 0 then
            load_selected()
        end
    end

    if gSelectorAutoPlay and (gFrameCount - gSelectorOpenedFrame) >= 180 then
        load_selected()
    end
end
hook_event(HOOK_UPDATE, update_selector)

local function refresh_queued_load_status()
    if gQueuedPath == nil then return end
    if gFrameCount - gQueuedFrame < 8 then return end
    local info = mb64_get_loaded_info()
    if info == nil then return end
    gLevelInfo = info
    gLoadStatus = "loaded " .. basename(gQueuedPath)
    gQueuedPath = nil
end
hook_event(HOOK_UPDATE, refresh_queued_load_status)

local function fmt_num(n)
    return string.format("%.0f", tonumber(n) or 0)
end

local function collision_probe_blocked(probe)
    if probe == nil then return false end
    local intended = tonumber(probe.intendedMag) or 0
    local speed = math.abs(tonumber(probe.forwardVel) or 0)
    local walls = tonumber(probe.wallCount) or 0
    local pushX = math.abs(tonumber(probe.wallPushX) or 0)
    local pushZ = math.abs(tonumber(probe.wallPushZ) or 0)
    return (intended > 12 and speed < 2 and walls > 0) or (pushX + pushZ > 0.5)
end

local function collision_debug_line(probe)
    if probe == nil then return "MB64 COLLISION PROBE UNAVAILABLE" end
    return string.format(
        "MB64_COLLISION frame=%d pos=(%s,%s,%s) grid=(%d,%d,%d) tile=%s/%s/%s floor=%s walls=%d push=(%.1f,%.1f) action=%08X input=%.1f speed=%.1f",
        tonumber(probe.frame) or 0,
        fmt_num(probe.x), fmt_num(probe.y), fmt_num(probe.z),
        tonumber(probe.gridX) or -1,
        tonumber(probe.gridY) or -1,
        tonumber(probe.gridZ) or -1,
        tostring(probe.tileType or "none"),
        tostring(probe.tileMat or "none"),
        tostring(probe.tileRot or "none"),
        fmt_num(probe.floorY),
        tonumber(probe.wallCount) or 0,
        tonumber(probe.wallPushX) or 0,
        tonumber(probe.wallPushZ) or 0,
        tonumber(probe.action) or 0,
        tonumber(probe.intendedMag) or 0,
        tonumber(probe.forwardVel) or 0)
end

local function update_collision_debug_logging()
    if not gCollisionDebug or mb64_get_collision_probe == nil then return end
    local probe = mb64_get_collision_probe()
    if probe == nil then return end
    local frame = tonumber(probe.frame) or 0
    if not collision_probe_blocked(probe) then return end
    if frame - gLastCollisionDebugLogFrame < 30 then return end
    gLastCollisionDebugLogFrame = frame
    log_to_console(collision_debug_line(probe), CONSOLE_MESSAGE_INFO)
end
hook_event(HOOK_UPDATE, update_collision_debug_logging)

local function render_text_panel(lines, x, y, scale, lineH)
    local maxWidth = 0
    for i = 1, #lines do
        maxWidth = math.max(maxWidth, djui_hud_measure_text(lines[i]) * scale)
    end
    djui_hud_set_color(255, 255, 255, 235)
    djui_hud_render_rect(x - COLLISION_HUD_PAD, y - COLLISION_HUD_PAD,
        maxWidth + COLLISION_HUD_PAD * 2, #lines * lineH + COLLISION_HUD_PAD * 2)
    djui_hud_set_color(0, 0, 0, 255)
    for i = 1, #lines do
        djui_hud_print_text(lines[i], x, y + (i - 1) * lineH, scale)
    end
end

local function render_collision_radar(probe)
    if probe == nil or probe.tiles == nil then return end
    djui_hud_set_color(255, 255, 255, 235)
    djui_hud_render_rect(COLLISION_RADAR_X - 3, COLLISION_RADAR_Y - 3,
        COLLISION_RADAR_CELL * 5 + 6, COLLISION_RADAR_CELL * 5 + 6)
    for i = 1, 25 do
        local tile = probe.tiles[i]
        local dx = (i - 1) % 5
        local dz = math.floor((i - 1) / 5)
        local x = COLLISION_RADAR_X + dx * COLLISION_RADAR_CELL
        local y = COLLISION_RADAR_Y + dz * COLLISION_RADAR_CELL
        if i == 13 then
            djui_hud_set_color(0, 0, 0, 255)
        elseif tile ~= nil and tile.present and tile.solid then
            djui_hud_set_color(220, 50, 50, 235)
        elseif tile ~= nil and tile.present then
            djui_hud_set_color(80, 140, 220, 210)
        else
            djui_hud_set_color(210, 210, 210, 210)
        end
        djui_hud_render_rect(x, y, COLLISION_RADAR_CELL - 1, COLLISION_RADAR_CELL - 1)
    end
    djui_hud_set_color(0, 0, 0, 255)
    djui_hud_print_text("TILES", COLLISION_RADAR_X, COLLISION_RADAR_Y - 12, 0.22)
end

local function render_collision_debug()
    if not gCollisionDebug or mb64_get_collision_probe == nil then return end
    local probe = mb64_get_collision_probe()
    if probe == nil then return end
    local floor = probe.floor or {}
    local walls = probe.walls or {}
    local wall = walls[1] or {}
    local status = collision_probe_blocked(probe) and "BLOCKED" or "CLEAR"
    local lines = {
        string.format("COLLISION %s  F:%d W:%d", status, tonumber(probe.frame) or 0, tonumber(probe.wallCount) or 0),
        string.format("POS %s %s %s  GRID %d %d %d", fmt_num(probe.x), fmt_num(probe.y), fmt_num(probe.z), tonumber(probe.gridX) or -1, tonumber(probe.gridY) or -1, tonumber(probe.gridZ) or -1),
        string.format("TILE T:%s M:%s R:%s SOL:%s", tostring(probe.tileType or "none"), tostring(probe.tileResolvedMat or probe.tileMat or "none"), tostring(probe.tileRot or "none"), probe.tileSolid and "Y" or "N"),
        string.format("FLOOR Y:%s T:%s N:%.2f %.2f %.2f", fmt_num(probe.floorY), tostring(floor.type or "none"), tonumber(floor.nx) or 0, tonumber(floor.ny) or 0, tonumber(floor.nz) or 0),
        string.format("WALL T:%s OBJ:%s N:%.2f %.2f %.2f", tostring(wall.type or "none"), wall.object and "Y" or "N", tonumber(wall.nx) or 0, tonumber(wall.ny) or 0, tonumber(wall.nz) or 0),
        string.format("PUSH %.1f %.1f  INPUT %.1f SPEED %.1f", tonumber(probe.wallPushX) or 0, tonumber(probe.wallPushZ) or 0, tonumber(probe.intendedMag) or 0, tonumber(probe.forwardVel) or 0),
    }
    render_text_panel(lines, COLLISION_HUD_X, COLLISION_HUD_Y, COLLISION_HUD_SCALE, COLLISION_HUD_LINE_H)
    render_collision_radar(probe)
end

local function render_selector()
    if not gSelectorOpen then return end

    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_NORMAL)
    djui_hud_set_color(0, 0, 0, 205)
    djui_hud_render_rect(28, 30, 264, 134)
    djui_hud_set_color(255, 255, 255, 255)
    djui_hud_print_text("MB64 LEVELS", 38, 40, 0.48)
    djui_hud_set_color(190, 190, 190, 230)
    djui_hud_print_text("A LOAD   D-PAD CHOOSE", 38, 54, 0.34)

    local startIndex = math.max(1, math.min(gSelectedIndex - 2, math.max(1, #gLevels - 4)))
    for i = startIndex, math.min(#gLevels, startIndex + 4) do
        local y = 72 + (i - startIndex) * 15
        if i == gSelectedIndex then
            djui_hud_set_color(245, 245, 245, 245)
            djui_hud_render_rect(36, y - 2, 246, 12)
            djui_hud_set_color(0, 0, 0, 255)
            djui_hud_print_text(level_label(gLevels[i]), 42, y, 0.36)
        else
            djui_hud_set_color(215, 215, 215, 230)
            djui_hud_print_text(level_label(gLevels[i]), 42, y, 0.36)
        end
    end

    djui_hud_set_color(185, 185, 185, 210)
    djui_hud_print_text(string.format("%d LEVELS", #gLevels), 38, 148, 0.32)
    mb64_e2e_mark_selector_visible(#gLevels, level_label(gLevels[gSelectedIndex]))
end

local function on_hud_render()
    if not gShowDebugHud then
        render_collision_debug()
        render_selector()
        return
    end

    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_NORMAL)

    local status = hud_text("MB64 " .. gLoadStatus)
    local statusWidth = djui_hud_measure_text(status) * HUD_STATUS_SCALE + 12
    djui_hud_set_color(255, 255, 255, 235)
    djui_hud_render_rect(HUD_STATUS_X - 2, HUD_STATUS_Y - 4, statusWidth, HUD_STATUS_BG_HEIGHT)
    djui_hud_set_color(0, 0, 0, 255)
    djui_hud_print_text(status, HUD_STATUS_X, HUD_STATUS_Y, HUD_STATUS_SCALE)

    if gLevelInfo ~= nil then
        local summary = hud_text(string.format("tiles %d objs %d theme %d author %s%s",
            gLevelInfo.tile_count,
            gLevelInfo.object_count,
            gLevelInfo.theme,
            gLevelInfo.author,
            gE2eGodMode and " god on" or ""))
        local summaryWidth = djui_hud_measure_text(summary) * HUD_SUMMARY_SCALE + 12
        djui_hud_set_color(255, 255, 255, 235)
        djui_hud_render_rect(HUD_STATUS_X - 2, HUD_SUMMARY_Y - 4, summaryWidth, HUD_SUMMARY_BG_HEIGHT)
        djui_hud_set_color(0, 0, 0, 255)
        djui_hud_print_text(summary, HUD_STATUS_X, HUD_SUMMARY_Y, HUD_SUMMARY_SCALE)
    end

    render_collision_debug()
    render_selector()
end
hook_event(HOOK_ON_HUD_RENDER, on_hud_render)
