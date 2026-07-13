-- name: MB64 Level Loader
-- incompatible: romhack
-- description: Load Mario Builder 64 (.mb64) levels into sm64coopdx.\nUse the mod menu to choose a level. For automated runs, set MB64_LEVEL or MB64_LEVEL_PATH before enabling this mod.\nThe loaded level data is available to other mods via mb64_get_loaded_level_info().

local MB64_EXTERNAL_LEVEL_DIR = "../../../assets"
local MB64_DISTRIBUTION_LEVEL_DIR = "../../mb64"
local MB64_DEFAULT_PATH = "../../../assets/Gargamel's Getaway.mb64"
local MB64_PACKAGED_LEVEL_DIR = "levels"
local MB64_PACKAGED_LEVEL_PATH = "levels/e2e.mb64"
local MB64_PACKET_LEVEL_REQUEST = 6401
local MB64_PACKET_LEVEL_CHUNK = 6402
local MB64_TRANSFER_CHUNK_SIZE = 1700
local MB64_SELECTOR_SHORTCUT_PRESSES = 4
local MB64_SELECTOR_SHORTCUT_WINDOW_FRAMES = 150
local MB64_SELECTOR_SHORTCUT_COOLDOWN_FRAMES = 60
local MB64_QUEUED_LOAD_RETRY_FRAMES = 120
local MB64_STAR_TRACKER_EMPTY_MASK = "0000000000000000"
local MB64_EXCLAMATION_BOX_WING_CAP = 0
local MB64_EXCLAMATION_BOX_METAL_CAP = 1
local MB64_EXCLAMATION_BOX_VANISH_CAP = 2
local MB64_EXCLAMATION_BOX_KOOPA_SHELL = 3
local MB64_EXCLAMATION_BOX_SINGLE_COIN = 4
local MB64_EXCLAMATION_BOX_THREE_COINS = 5
local MB64_EXCLAMATION_BOX_TEN_COINS = 6

gGlobalSyncTable.mb64ActiveLevelPath = gGlobalSyncTable.mb64ActiveLevelPath or ""
gGlobalSyncTable.mb64ActiveLevelName = gGlobalSyncTable.mb64ActiveLevelName or ""
gGlobalSyncTable.mb64ActiveLevelSize = gGlobalSyncTable.mb64ActiveLevelSize or 0
gGlobalSyncTable.mb64ActiveLevelHash = gGlobalSyncTable.mb64ActiveLevelHash or ""
gGlobalSyncTable.mb64ActiveLevelVersion = gGlobalSyncTable.mb64ActiveLevelVersion or 0
gGlobalSyncTable.mb64CollectedStarMask = gGlobalSyncTable.mb64CollectedStarMask or MB64_STAR_TRACKER_EMPTY_MASK
gGlobalSyncTable.mb64CollectedStarMaskVersion = gGlobalSyncTable.mb64CollectedStarMaskVersion or 0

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
local gLevelDir = mb64_get_env("MB64_LEVEL_DIR") or MB64_DISTRIBUTION_LEVEL_DIR
local gE2eCommandFile = mb64_get_env("MB64_E2E_COMMAND_FILE")
local gE2eFocusFile = mb64_get_env("MB64_E2E_FOCUS_FILE")
local gE2eFocusObjects = mb64_get_env("MB64_E2E_FOCUS_OBJECTS")
local gE2eFocusTarget = mb64_get_env("MB64_E2E_FOCUS_TARGET")
local gE2eFocusDebug = mb64_get_env("MB64_E2E_FOCUS_DEBUG") == "1"
local gLastE2eFocusDispatchWarningFrame = -10000
local gLastE2eFocusEmptyPollFrame = -10000
local gLastE2eFocusPollDebugFrame = -10000
local gE2eFocusConfigLogged = false
local gE2eCameraSpinEnv = mb64_get_env("MB64_E2E_CAMERA_SPIN")
local gE2eCameraSpinStepEnv = mb64_get_env("MB64_E2E_CAMERA_SPIN_STEP")
local gPackagedLevelPath = nil
local gPackagedAutoload = mb64_get_env("MB64_E2E_PACKAGED_AUTOLOAD") ~= nil
local gE2eLocalLoad = mb64_get_env("MB64_E2E_LOCAL_LOAD") == "1"
local gShouldAutoLoad = gEnvLevelPath ~= nil
local gLoaderState = {
    autoLoadRequested = false,
    modMenuRegistrationAttempted = false,
    modMenuRegistered = false,
}
local gSelectorAutoPlay = mb64_get_env("MB64_E2E_LEVEL_SELECTOR_AUTOPLAY") ~= nil
local gE2eGodMode = mb64_get_env("MB64_E2E_GOD_MODE") ~= nil
local gE2eHudEnabled = mb64_get_env("MB64_E2E_BUILD_ID") ~= nil
    or mb64_get_env("MB64_E2E_TEST_LABEL_FILE") ~= nil
    or mb64_get_env("MB64_E2E_STATE_FILE") ~= nil
    or gE2eFocusObjects ~= nil
local gE2eCleanVisualHud = mb64_get_env("MB64_E2E_CLEAN_VISUAL_HUD") == "1"
    or (mb64_get_env("MB64_E2E_STATE_FILE") ~= nil and mb64_get_env("MB64_E2E_KEEP_LOADER_HUD") ~= "1")
local gShowDebugHud = gE2eHudEnabled and not gE2eCleanVisualHud
local function env_truthy(value)
    if value == nil then return false end
    local normalized = tostring(value):lower():gsub("^%s+", ""):gsub("%s+$", "")
    return normalized ~= "" and normalized ~= "0" and normalized ~= "false"
end

local function debug_overlay_metrics(value)
    local metrics = { pos = false, coll = false, perf = false, obj = false }
    if not env_truthy(value) then return metrics end
    local normalized = tostring(value):lower():gsub("^%s+", ""):gsub("%s+$", "")
    if normalized == "1" or normalized == "true" then
        metrics.pos = true
        metrics.coll = true
        metrics.perf = true
        return metrics
    end
    for token in normalized:gmatch("[^,]+") do
        token = token:gsub("^%s+", ""):gsub("%s+$", "")
        if metrics[token] ~= nil then metrics[token] = true end
    end
    return metrics
end

local gDebugOverlayMetrics = debug_overlay_metrics(mb64_get_env("MB64_DEBUG_OVERLAY"))
local gCompactOverlay = {
    enabled = gDebugOverlayMetrics.pos or gDebugOverlayMetrics.coll or gDebugOverlayMetrics.perf,
    metrics = gDebugOverlayMetrics,
    x = 4,
    bottomMargin = 4,
    scale = 0.19,
    lineH = 5.5,
    padX = 3,
    padY = 2,
    sectionBarW = 1,
    sectionGap = 2,
    columnGap = 4,
    measuredWidth = 0,
}
local gCollisionDebug = gDebugOverlayMetrics.coll
local gObjectDebug = gDebugOverlayMetrics.obj
local gStarTrackerEnabled = mod_storage_load_bool ~= nil and mod_storage_load_bool("star_tracker_enabled", true) or true
local gStarTrackerSortByCompletion = mod_storage_load_bool ~= nil and mod_storage_load_bool("star_tracker_sort_by_completion", false) or false
local gForceHostLevelDownload = mb64_get_env("MB64_FORCE_HOST_LEVEL_DOWNLOAD") == "1"
local gLastCollisionDebugLogFrame = -9999
local gLastCollisionDebugSignature = ""
local gCollisionStuckStartFrame = nil
local gCollisionStuckStartX = 0
local gCollisionStuckStartZ = 0
local gCollisionStuckLastLogFrame = -9999
local gInputDebug = mb64_get_env("MB64_DEBUG_INPUT") == "1"
local gLastInputDebugSignature = ""
local gLastInputDebugFrame = -9999
local gPeerDeathPlaneProbe = mb64_get_env("MB64_E2E_PEER_DEATH_PLANE_PROBE") == "1"
local gPeerDeathPlaneProbeLevel = mb64_get_env("MB64_E2E_PEER_DEATH_PLANE_LEVEL")
local gPeerDeathPlaneProbeStarted = false
local gPeerDeathPlaneProbeEarliestFrame = 0
local gPeerDeathPlaneProbeLastSkipFrame = -9999

local gLevels = {}
local gSelectedIndex = 1
local gLevelButtonHooks = {}
local gCurrentPath = gEnvLevelPath or gPackagedLevelPath or MB64_DEFAULT_PATH
local gLoadStatus = "not loaded"
local gLevelInfo = nil
local gQueuedPath = nil
local gQueuedFrame = 0
local gQueuedHostSyncFreshSpawn = false
local gCloseMenuAfterClick = false
local gModsReady = false
local gAppliedHostLevelVersion = 0
local gPendingHostTransfer = nil
local gNetworkLoadingActive = false
local gNetworkLoadingName = ""
local gNetworkLoadingVersion = 0
local gFrameCount = 0
local gLastHostSyncProbeFrame = -9999
local gLastE2eCommand = ""
local gLastE2eFocusTarget = ""
local gLastE2eFocusSerial = -1
local gSavedStayInLevelAfterStar = nil
local gSavedShowStarDialog = nil
local gLoadedStarStorageKey = nil
local gLoadedStarMask = nil
local gSelectorShortcutPresses = 0
local gSelectorShortcutFirstFrame = 0
local gSelectorShortcutCooldownUntil = 0
local gSelectorShortcutLWasDown = false
local MB64_E2E_CAMERA_SPIN_MAX = 0x10000
local MB64_E2E_CAMERA_SPIN_DEFAULT_STEP = 0x0060
local gE2eCameraSpinContinuous = gE2eCameraSpinEnv ~= nil
    and gE2eCameraSpinEnv ~= ""
    and gE2eCameraSpinEnv ~= "0"
local gE2eCameraSpinActive = gE2eCameraSpinContinuous
local gE2eCameraSpinProgress = 0
local gE2eCameraSpinYaw = 0
local gE2eCameraSpinStep = tonumber(gE2eCameraSpinStepEnv or "") or MB64_E2E_CAMERA_SPIN_DEFAULT_STEP
if gE2eCameraSpinStep == 0 then
    gE2eCameraSpinStep = MB64_E2E_CAMERA_SPIN_DEFAULT_STEP
end
local HUD_STATUS_X = 4
local HUD_STATUS_Y = 72
local HUD_SUMMARY_Y = 91
local HUD_STATUS_SCALE = 0.28
local HUD_SUMMARY_SCALE = 0.22
local HUD_STATUS_BG_HEIGHT = 15
local HUD_SUMMARY_BG_HEIGHT = 13
local COLLISION_HUD_X = 6
local COLLISION_HUD_Y = 106
local COLLISION_HUD_SCALE = 0.40
local COLLISION_HUD_LINE_H = 11
local COLLISION_HUD_PAD = 4
local COLLISION_LOG_INTERVAL_FRAMES = 15
local COLLISION_LINE_SIZE = 5.5

local function restore_mb64_cap_music()
    if gLevelValues ~= nil then
        gLevelValues.wingCapSequence = SEQ_EVENT_POWERUP
        gLevelValues.vanishCapSequence = SEQ_EVENT_POWERUP
        gLevelValues.metalCapSequence = SEQ_EVENT_METAL_CAP
    end
    if smlua_audio_utils_reset_sequence == nil then return end
    smlua_audio_utils_reset_sequence(SEQ_EVENT_POWERUP)
    smlua_audio_utils_reset_sequence(SEQ_EVENT_METAL_CAP)
end

local function register_mb64_music()
    if smlua_audio_utils_replace_sequence == nil then return end
    local bank = {
        LEVEL_UNDERGROUND = 0x15,
        MENU_STAR_SELECT = 0x0D,
        MENU_TITLE_SCREEN = 0x11,
        MB64_CUSTOM = 0x25,
        -- CoopDx's compiled bank 0x11 is semantically identical to MB64's
        -- source bank 0x11, so this keeps the authored instrumentation.
        MB64_BUBBLEGLOOP_SWAMP = 0x11,
        -- Forever Forest only selects instruments 0, 3, 4, 7, and 12; those
        -- definitions and envelopes match MB64's source bank 0x25 exactly.
        MB64_FOREVER_FOREST = 0x25,
        -- MB64 and CoopDx's bank 0x19 definitions are semantically identical.
        MB64_RED_HOT_RESERVOIR = 0x19,
    }
    local sequence = {
        FARM = 0x25,
        SMS_SECRET_COURSE = 0x65,
        SKYLOFT = 0x6B,
        YI_CRYSTAL_CAVES = 0x6D,
        MK8_RAINBOW_ROAD = 0x73,
        BK_BUBBLEGLOOP_SWAMP = 0x37,
        PM_FOREVER_FOREST = 0x72,
        SPM_LINELAND_ROAD = 0x67,
        RED_HOT_RESERVOIR = 0x28,
    }
    local music = {
        HAZY_MAZE_CAVE = { seq = SEQ_LEVEL_UNDERGROUND, bank = bank.LEVEL_UNDERGROUND, volume = 85, file = "0C_level_underground" },
        LONELY_FLOATING_FARM = { seq = sequence.FARM, bank = bank.MENU_STAR_SELECT, volume = 80, file = "25_farm" },
        SMS_SECRET_COURSE = { seq = sequence.SMS_SECRET_COURSE, bank = bank.MENU_TITLE_SCREEN, volume = 80, file = "65_sms_secret_course" },
        SKYLOFT = { seq = sequence.SKYLOFT, bank = bank.MB64_CUSTOM, volume = 70, file = "6B_ss_skyloft" },
        YI_CRYSTAL_CAVES = { seq = sequence.YI_CRYSTAL_CAVES, bank = bank.MB64_CUSTOM, volume = 80, file = "6D_yi_crystal_caves" },
        MK8_RAINBOW_ROAD = { seq = sequence.MK8_RAINBOW_ROAD, bank = bank.MB64_CUSTOM, volume = 75, file = "73_mk8_rainbow_road" },
        BUBBLEGLOOP_SWAMP = { seq = sequence.BK_BUBBLEGLOOP_SWAMP, bank = bank.MB64_BUBBLEGLOOP_SWAMP, volume = 80, file = "37_bk_bubblegloop_swamp" },
        FOREVER_FOREST = { seq = sequence.PM_FOREVER_FOREST, bank = bank.MB64_FOREVER_FOREST, volume = 80, file = "72_pm_forever_forest" },
        LINELAND_ROAD = { seq = sequence.SPM_LINELAND_ROAD, bank = bank.MB64_CUSTOM, volume = 80, file = "67_spm_lineland_road" },
        RED_HOT_RESERVOIR = { seq = sequence.RED_HOT_RESERVOIR, bank = bank.MB64_RED_HOT_RESERVOIR, volume = 100, file = "28_redhot" },
    }
    for _, item in pairs(music) do
        smlua_audio_utils_replace_sequence(item.seq, item.bank, item.volume, item.file)
    end
end

local function register_mb64_box_contents()
    if set_exclamation_box_contents == nil then return end
    set_exclamation_box_contents({
        { id = MB64_EXCLAMATION_BOX_WING_CAP, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_WING_CAP, behavior = id_bhvWingCap },
        { id = MB64_EXCLAMATION_BOX_METAL_CAP, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_METAL_CAP, behavior = id_bhvMetalCap },
        { id = MB64_EXCLAMATION_BOX_VANISH_CAP, unused = 0, firstByte = 0, model = E_MODEL_MARIOS_CAP, behavior = id_bhvVanishCap },
        { id = MB64_EXCLAMATION_BOX_KOOPA_SHELL, unused = 0, firstByte = 0, model = E_MODEL_KOOPA_SHELL, behavior = id_bhvKoopaShell },
        { id = MB64_EXCLAMATION_BOX_SINGLE_COIN, unused = 0, firstByte = 0, model = E_MODEL_YELLOW_COIN, behavior = id_bhvSingleCoinGetsSpawned },
        { id = MB64_EXCLAMATION_BOX_THREE_COINS, unused = 0, firstByte = 0, model = E_MODEL_NONE, behavior = id_bhvThreeCoinsSpawn },
        { id = MB64_EXCLAMATION_BOX_TEN_COINS, unused = 0, firstByte = 0, model = E_MODEL_NONE, behavior = id_bhvTenCoinsSpawn },
    })
end

local function basename(path)
    return (path:gsub("\\", "/"):match("([^/]+)$") or path)
end

local function mb64_multiplayer_log(message)
    local line = "[MB64_MULTIPLAYER] " .. message
    log_to_console(line, CONSOLE_MESSAGE_INFO)
    if print ~= nil then
        print(line)
    end
end

local function mb64_e2e_focus_log(message, level)
    local line = "[MB64_E2E_FOCUS] " .. message
    log_to_console(line, level or CONSOLE_MESSAGE_INFO)
    if print ~= nil then
        print(line)
    end
end

local function mb64_level_stem(name)
    return (basename(name or ""):gsub("%.mb64$", ""))
end

local function mb64_normalized_level_stem(name)
    return mb64_level_stem(name):lower():gsub("[^a-z0-9]+", "")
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

local function normalize_star_mask(mask)
    mask = tostring(mask or ""):lower():match("^[0-9a-f]+$") and tostring(mask):lower() or MB64_STAR_TRACKER_EMPTY_MASK
    if #mask > 16 then
        mask = mask:sub(#mask - 15)
    end
    if #mask < 16 then
        mask = string.rep("0", 16 - #mask) .. mask
    end
    return mask
end

local function star_mask_count(mask)
    local counts = {
        ["0"] = 0, ["1"] = 1, ["2"] = 1, ["3"] = 2,
        ["4"] = 1, ["5"] = 2, ["6"] = 2, ["7"] = 3,
        ["8"] = 1, ["9"] = 2, a = 2, b = 3,
        c = 2, d = 3, e = 3, f = 4,
    }
    mask = normalize_star_mask(mask)
    local total = 0
    for i = 1, #mask do
        total = total + (counts[mask:sub(i, i)] or 0)
    end
    return total
end

local function hydrate_level_metadata(level)
    if level == nil or level.mb64MetadataLoaded then return level end
    level.mb64MetadataLoaded = true
    if mb64_level_file_info == nil then return level end
    local info = mb64_level_file_info(level.path or "")
    if info == nil or not info.exists then return level end
    level.hash = info.hash or level.hash
    level.size = tonumber(info.size) or level.size
    level.totalStars = tonumber(info.total_stars) or 0
    if level.name == nil and info.name ~= nil then
        level.name = info.name
    end
    return level
end

local function star_storage_key_for_level(level)
    level = hydrate_level_metadata(level)
    if level == nil or level.hash == nil or level.hash == "" then return nil end
    return string.format("star_mask:%s:%s", tostring(level.hash), tostring(level.size or 0))
end

local function star_storage_key_for_path(path)
    if path == nil or path == "" or mb64_level_file_info == nil then return nil, 0 end
    local info = mb64_level_file_info(path)
    if info == nil or not info.exists or info.hash == nil or info.hash == "" then return nil, 0 end
    return string.format("star_mask:%s:%s", tostring(info.hash), tostring(info.size or 0)),
        tonumber(info.total_stars) or 0
end

local function saved_star_mask_for_key(key)
    if key == nil or mod_storage_load == nil then return MB64_STAR_TRACKER_EMPTY_MASK end
    return normalize_star_mask(mod_storage_load(key, MB64_STAR_TRACKER_EMPTY_MASK))
end

function gLoaderState.currentCollectedStarMask()
    if mb64_get_collected_star_mask == nil then return MB64_STAR_TRACKER_EMPTY_MASK end
    return normalize_star_mask(mb64_get_collected_star_mask())
end

function gLoaderState.hostSyncedStarMask()
    return normalize_star_mask(gGlobalSyncTable.mb64CollectedStarMask or MB64_STAR_TRACKER_EMPTY_MASK)
end

local function level_star_progress(level)
    level = hydrate_level_metadata(level)
    local total = tonumber(level ~= nil and level.totalStars or 0) or 0
    local key = star_storage_key_for_level(level)
    local mask = saved_star_mask_for_key(key)
    local collected = star_mask_count(mask)
    if total > 0 and collected > total then collected = total end
    return collected, total, mask
end

local function level_completion(level)
    local collected, total = level_star_progress(level)
    if total <= 0 then return -1 end
    return collected / total
end

local function level_menu_label(level)
    return level_label(level)
end

local function level_star_tracker_text(level)
    if not gStarTrackerEnabled then return "" end
    local collected, total = level_star_progress(level)
    return string.format("%d/%d", collected, total)
end

local function update_level_button_accessory(hookIndex, level)
    if update_mod_menu_element_right_text == nil then return end
    local text = level_star_tracker_text(level)
    update_mod_menu_element_right_text(hookIndex, text, text ~= "" and "star" or "")
end

local function level_matches_path(level, path)
    if level == nil or path == nil or path == "" then return false end
    local levelPath = level.path or ""
    local desiredName = basename(path)
    if levelPath == path then return true end
    if basename(levelPath) == desiredName then return true end
    if level.name == desiredName then return true end
    return level_label(level) == mb64_level_stem(desiredName)
end

local function select_level_by_path(path)
    for i = 1, #gLevels do
        if level_matches_path(gLevels[i], path) then
            gSelectedIndex = i
            return true
        end
    end
    return false
end

local function selector_e2e_summary(selected, source)
    local lines = { selected or "" }
    table.insert(lines, "open_source=" .. tostring(source or "unknown"))
    table.insert(lines, "shortcut_required_presses=" .. tostring(MB64_SELECTOR_SHORTCUT_PRESSES))
    table.insert(lines, "star_tracker_enabled=" .. (gStarTrackerEnabled and "1" or "0"))
    table.insert(lines, "star_tracker_sort_by_completion=" .. (gStarTrackerSortByCompletion and "1" or "0"))
    for i = 1, #gLevels do
        local collected, total = level_star_progress(gLevels[i])
        table.insert(lines, string.format("row_%d=%s", i, level_label(gLevels[i])))
        table.insert(lines, string.format("row_%d_button=%s", i, level_menu_label(gLevels[i])))
        table.insert(lines, string.format("row_%d_stars=%d/%d", i, collected, total))
        table.insert(lines, string.format("row_%d_completion=%d", i, total > 0 and math.floor((collected * 100) / total) or -1))
        table.insert(lines, string.format("row_%d_star_tracker=%d", i, gStarTrackerEnabled and 1 or 0))
        table.insert(lines, string.format("row_%d_left_aligned=1", i))
    end
    return table.concat(lines, "\n")
end

local function sync_level_menu_highlight()
    if update_mod_menu_element_highlighted == nil then return end
    local shouldHighlight = gLevelInfo ~= nil
    for i = 1, #gLevelButtonHooks do
        local hookIndex = gLevelButtonHooks[i]
        if hookIndex ~= nil then
            update_mod_menu_element_highlighted(hookIndex, shouldHighlight and i == gSelectedIndex)
        end
    end
end

local function refresh_level_button_labels()
    if update_mod_menu_element_name == nil then return end
    for i = 1, #gLevelButtonHooks do
        local hookIndex = gLevelButtonHooks[i]
        if hookIndex ~= nil and gLevels[i] ~= nil then
            update_mod_menu_element_name(hookIndex, level_menu_label(gLevels[i]))
            update_level_button_accessory(hookIndex, gLevels[i])
        end
    end
end

local refresh_levels
local load_selected
local apply_host_level_sync

local function is_host_authority()
    return network_is_server == nil or network_is_server()
end

local function begin_network_level_epoch(version)
    local epoch = tonumber(version) or 0
    if epoch > 0 and mb64_set_network_epoch ~= nil then
        mb64_set_network_epoch(epoch)
    end
end

function gLoaderState.publishHostStarMask(mask)
    if not is_host_authority() then return end
    local normalized = normalize_star_mask(mask or gLoaderState.currentCollectedStarMask())
    if normalize_star_mask(gGlobalSyncTable.mb64CollectedStarMask) == normalized then return end
    gGlobalSyncTable.mb64CollectedStarMask = normalized
    gGlobalSyncTable.mb64CollectedStarMaskVersion = (tonumber(gGlobalSyncTable.mb64CollectedStarMaskVersion) or 0) + 1
end

local function publish_host_level(path)
    if not is_host_authority() then return end
    local info = mb64_level_file_info ~= nil and mb64_level_file_info(path or "") or nil
    gLoaderState.publishHostStarMask()
    gGlobalSyncTable.mb64ActiveLevelPath = path or ""
    gGlobalSyncTable.mb64ActiveLevelName = basename(path or "")
    gGlobalSyncTable.mb64ActiveLevelSize = info ~= nil and info.exists and (tonumber(info.size) or 0) or 0
    gGlobalSyncTable.mb64ActiveLevelHash = info ~= nil and info.exists and (info.hash or "") or ""
    gGlobalSyncTable.mb64ActiveLevelVersion = (tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0) + 1
    gAppliedHostLevelVersion = tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0
end

local function republish_host_level()
    if not is_host_authority() then return end
    if gCurrentPath == nil or gCurrentPath == "" then return end
    if gLevelInfo == nil and mb64_get_loaded_level_info ~= nil then
        gLevelInfo = mb64_get_loaded_level_info()
    end
    if gLevelInfo == nil then return end
    publish_host_level(gCurrentPath)
end

local function update_network_loading_e2e()
    if mb64_e2e_set_network_loading == nil then return end
    local downloaded = 0
    local total = 0
    if gPendingHostTransfer ~= nil then
        downloaded = tonumber(gPendingHostTransfer.nextOffset) or 0
        total = tonumber(gPendingHostTransfer.size) or 0
    end
    mb64_e2e_set_network_loading(
        gNetworkLoadingActive and 1 or 0,
        tonumber(gNetworkLoadingVersion) or 0,
        downloaded,
        total)
end

local function enter_network_loading(version, name, status)
    if is_host_authority() then return end
    gNetworkLoadingActive = true
    gNetworkLoadingVersion = tonumber(version) or 0
    gNetworkLoadingName = basename(name or "")
    if status ~= nil then
        gLoadStatus = status
    end
    update_network_loading_e2e()
end

local function leave_network_loading(version)
    if not gNetworkLoadingActive then
        update_network_loading_e2e()
        return
    end
    local requestedVersion = tonumber(version) or 0
    if requestedVersion ~= 0 and requestedVersion ~= gNetworkLoadingVersion then
        update_network_loading_e2e()
        return
    end
    gNetworkLoadingActive = false
    gNetworkLoadingName = ""
    gNetworkLoadingVersion = 0
    update_network_loading_e2e()
end

local function resolve_host_level_path(hostPath, hostName)
    local desiredName = basename(hostName or hostPath or "")
    local desiredStem = mb64_level_stem(desiredName)
    refresh_levels()
    for i = 1, #gLevels do
        local level = gLevels[i]
        local levelPath = level.path or ""
        local levelName = level.name or basename(levelPath)
        if levelPath == hostPath
            or basename(levelPath) == desiredName
            or levelName == desiredName
            or level_label(level) == desiredStem then
            return levelPath
        end
    end
    return hostPath
end

local function append_levels_from(dir, seen)
    if dir == nil or dir == "" or mb64_list_levels == nil then return end
    local levels = mb64_list_levels(dir)
    for i = 1, #levels do
        local level = levels[i]
        local key = level.path or level.name
        if key ~= nil and seen[key] == nil then
            seen[key] = true
            table.insert(gLevels, level)
        end
    end
end

function refresh_levels()
    gLevels = {}
    local seen = {}
    append_levels_from(gLevelDir, seen)
    if mb64_get_env("MB64_LEVEL_DIR") == nil then
        append_levels_from(MB64_DISTRIBUTION_LEVEL_DIR, seen)
        append_levels_from(packaged_level_dir(), seen)
        append_levels_from(MB64_EXTERNAL_LEVEL_DIR, seen)
    end
    if gStarTrackerEnabled and gStarTrackerSortByCompletion then
        table.sort(gLevels, function(a, b)
            local ac = level_completion(a)
            local bc = level_completion(b)
            if ac ~= bc then return ac > bc end
            return level_label(a) < level_label(b)
        end)
    else
        table.sort(gLevels, function(a, b) return (a.name or "") < (b.name or "") end)
    end
    if #gLevels == 0 then
        gLevels = {
            { name = basename(MB64_DEFAULT_PATH), path = MB64_DEFAULT_PATH },
        }
    end
    if gSelectedIndex < 1 then gSelectedIndex = 1 end
    if gSelectedIndex > #gLevels then gSelectedIndex = #gLevels end
    local selectedLoadedLevel = false
    if gLevelInfo ~= nil then
        selectedLoadedLevel = select_level_by_path(gCurrentPath)
    end
    if not selectedLoadedLevel and (gPreferredLevelPath ~= nil or gPreferredLevelName ~= nil) then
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
    if gEnvLevelPath == nil and gLevelInfo == nil and gLevels[gSelectedIndex] ~= nil then
        gCurrentPath = gLevels[gSelectedIndex].path
    end
    refresh_level_button_labels()
end

local function selected_level()
    return gLevels[gSelectedIndex]
end

local function select_level(index)
    if #gLevels == 0 then return end
    gSelectedIndex = index
    if gSelectedIndex < 1 then gSelectedIndex = #gLevels end
    if gSelectedIndex > #gLevels then gSelectedIndex = 1 end
    local level = selected_level()
    if level ~= nil then
        gCurrentPath = level.path
        gLoadStatus = "selected " .. level_label(level)
    end
end

local function acknowledge_menu_selector(source)
    refresh_levels()
    sync_level_menu_highlight()
    refresh_level_button_labels()
    local level = selected_level()
    if mb64_open_active_mod_menu ~= nil then
        mb64_open_active_mod_menu()
    elseif mb64_e2e_open_active_mod_menu ~= nil then
        mb64_e2e_open_active_mod_menu()
    elseif djui_open_pause_menu ~= nil then
        djui_open_pause_menu()
    end
    if mb64_e2e_mark_selector_visible ~= nil then
        mb64_e2e_mark_selector_visible(#gLevels, selector_e2e_summary(level ~= nil and level_label(level) or "", source))
    end
    gLoadStatus = "use mod menu"
    if gSelectorAutoPlay then
        gSelectorAutoPlay = false
        load_selected()
    end
end

local function reset_selector_shortcut()
    gSelectorShortcutPresses = 0
    gSelectorShortcutFirstFrame = 0
    gSelectorShortcutLWasDown = false
end

local function update_selector_shortcut()
    local m = gMarioStates[0]
    if m == nil or m.controller == nil then return end
    if is_game_paused ~= nil and is_game_paused() then
        reset_selector_shortcut()
        return
    end

    local frame = gFrameCount
    local pressed = tonumber(m.controller.buttonPressed) or 0
    local down = tonumber(m.controller.buttonDown) or 0
    local lBumperPressed = (pressed & L_TRIG) ~= 0
    local lBumperDown = (down & L_TRIG) ~= 0
    if frame < gSelectorShortcutCooldownUntil then
        gSelectorShortcutLWasDown = lBumperDown
        return
    end

    if not lBumperPressed and lBumperDown and not gSelectorShortcutLWasDown then
        lBumperPressed = true
    end
    gSelectorShortcutLWasDown = lBumperDown

    if not lBumperPressed then
        return
    end

    if gSelectorShortcutPresses == 0
        or frame - gSelectorShortcutFirstFrame > MB64_SELECTOR_SHORTCUT_WINDOW_FRAMES then
        gSelectorShortcutPresses = 1
        gSelectorShortcutFirstFrame = frame
    else
        gSelectorShortcutPresses = gSelectorShortcutPresses + 1
    end

    if gSelectorShortcutPresses >= MB64_SELECTOR_SHORTCUT_PRESSES then
        reset_selector_shortcut()
        gSelectorShortcutCooldownUntil = frame + MB64_SELECTOR_SHORTCUT_COOLDOWN_FRAMES
        acknowledge_menu_selector("shortcut_l_bumper")
    end
end

local function do_load(source)
    local hostSynced = source == "host_sync"
    if not hostSynced and not is_host_authority() then
        if not gE2eLocalLoad then
            gLoadStatus = "waiting for host"
            log_to_console("[MB64] Clients cannot load MB64 levels directly; waiting for host", CONSOLE_MESSAGE_INFO)
            return false
        end
    end

    local loadFn = hostSynced and mb64_load_host_synced_file or mb64_load_file
    if loadFn == nil then loadFn = mb64_load_file end
    restore_mb64_cap_music()
    local starKey = nil
    if gStarTrackerEnabled then
        starKey = star_storage_key_for_path(gCurrentPath)
        if mb64_seed_next_collected_star_mask ~= nil then
            local seedMask = hostSynced and gLoaderState.hostSyncedStarMask() or (starKey ~= nil and saved_star_mask_for_key(starKey) or nil)
            if seedMask ~= nil then
                mb64_seed_next_collected_star_mask(seedMask)
            end
        end
    end
    local ok = loadFn(gCurrentPath)
    if ok then
        restore_mb64_cap_music()
        gLevelInfo = mb64_get_loaded_level_info()
        if gStarTrackerEnabled and starKey ~= nil then
            gLoadedStarStorageKey = starKey
            gLoadedStarMask = gLevelInfo ~= nil and normalize_star_mask(gLevelInfo.collected_star_mask) or saved_star_mask_for_key(starKey)
        end
        gLoadStatus = "loaded " .. basename(gCurrentPath)
        gQueuedPath = nil
        gQueuedHostSyncFreshSpawn = false
        if hostSynced then
            leave_network_loading(nil)
            mb64_multiplayer_log(string.format("role=client event=loaded path=%s source=direct", gCurrentPath))
        end
        if not hostSynced then
            publish_host_level(gCurrentPath)
        end
        log_to_console("[MB64] Loaded: " .. gCurrentPath, CONSOLE_MESSAGE_INFO)
    else
        gLevelInfo = nil
        gLoadStatus = "FAILED " .. basename(gCurrentPath)
        if hostSynced then
            leave_network_loading(nil)
        end
        log_to_console("[MB64] FAILED to load: " .. gCurrentPath, CONSOLE_MESSAGE_ERROR)
    end
end

local function request_level_load(path, statusPrefix)
    if path == nil or path == "" then return false end
    if not is_host_authority() and not gE2eLocalLoad then
        gLoadStatus = "waiting for host"
        log_to_console("[MB64] Clients cannot load MB64 levels directly; waiting for host", CONSOLE_MESSAGE_INFO)
        return false
    end
    gCurrentPath = path
    begin_network_level_epoch((tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0) + 1)
    restore_mb64_cap_music()
    if gStarTrackerEnabled and mb64_seed_next_collected_star_mask ~= nil then
        local starKey = star_storage_key_for_path(gCurrentPath)
        if starKey ~= nil then
            mb64_seed_next_collected_star_mask(saved_star_mask_for_key(starKey))
        end
    end
    if mb64_request_load_file ~= nil then
        local ok = mb64_request_load_file(gCurrentPath)
        if ok then
            gLoadStatus = (statusPrefix or "queued") .. " " .. basename(gCurrentPath)
            gQueuedPath = gCurrentPath
            gQueuedFrame = gFrameCount
            gQueuedHostSyncFreshSpawn = false
        else
            gLoadStatus = "FAILED " .. basename(gCurrentPath)
        end
        return ok
    end
    return do_load("host")
end

function gLoaderState.maybeRequestAutoloadLevel(source)
    if not gShouldAutoLoad or gLoaderState.autoLoadRequested or gQueuedPath ~= nil or gLevelInfo ~= nil then return end
    if not is_host_authority() and not gE2eLocalLoad then
        gLoadStatus = "waiting for host"
        return
    end
    if request_level_load(gCurrentPath, "queued") then
        gLoaderState.autoLoadRequested = true
        log_to_console("[MB64] Auto-load queued from " .. source, CONSOLE_MESSAGE_INFO)
    end
end

local function level_file_matches(path, expectedSize, expectedHash)
    if path == nil or path == "" or expectedHash == nil or expectedHash == "" then return false end
    if mb64_level_file_info == nil then return false end
    local info = mb64_level_file_info(path)
    return info ~= nil
        and info.exists
        and tostring(info.hash or "") == tostring(expectedHash)
        and tonumber(info.size) == tonumber(expectedSize)
end

local function request_host_synced_load(path, version)
    gAppliedHostLevelVersion = version
    gCurrentPath = path
    begin_network_level_epoch(version)
    restore_mb64_cap_music()
    enter_network_loading(version, basename(path), "syncing " .. basename(path))
    local requestFn = mb64_request_host_synced_load_file or mb64_request_load_file
    if requestFn ~= nil then
        if gStarTrackerEnabled and mb64_seed_next_collected_star_mask ~= nil then
            mb64_seed_next_collected_star_mask(gLoaderState.hostSyncedStarMask())
        end
        local ok = requestFn(gCurrentPath)
        if ok then
            gLoadStatus = "syncing " .. basename(gCurrentPath)
            gQueuedPath = gCurrentPath
            gQueuedFrame = gFrameCount
            gQueuedHostSyncFreshSpawn = true
            mb64_multiplayer_log(string.format("role=client event=host-level-requested version=%d path=%s", tonumber(version) or 0, gCurrentPath))
        else
            gLoadStatus = "FAILED host sync " .. basename(gCurrentPath)
            gQueuedHostSyncFreshSpawn = false
            leave_network_loading(version)
        end
    else
        do_load("host_sync")
    end
end

local function begin_host_level_transfer(version, hostPath, hostName, hostSize, hostHash)
    local displayName = hostName ~= "" and hostName or basename(hostPath)
    enter_network_loading(version, displayName, "downloading " .. basename(displayName))
    local resolved = resolve_host_level_path(hostPath, hostName)
    if not gForceHostLevelDownload and level_file_matches(resolved, hostSize, hostHash) then
        gPendingHostTransfer = nil
        request_host_synced_load(resolved, version)
        return
    end

    local cachePath = mb64_level_cache_path ~= nil and mb64_level_cache_path(hostName ~= "" and hostName or basename(hostPath), hostHash) or nil
    if not gForceHostLevelDownload and level_file_matches(cachePath, hostSize, hostHash) then
        gPendingHostTransfer = nil
        request_host_synced_load(cachePath, version)
        return
    end

    if cachePath == nil or cachePath == "" then
        gLoadStatus = "FAILED host level cache " .. basename(displayName)
        leave_network_loading(version)
        return
    end

    gAppliedHostLevelVersion = version
    gPendingHostTransfer = {
        version = version,
        hostPath = hostPath,
        name = displayName,
        size = tonumber(hostSize) or 0,
        hash = hostHash,
        path = cachePath,
        nextOffset = 0,
        requestedOffset = -1,
        requestFrame = -9999,
    }
    gLoadStatus = "downloading " .. basename(gPendingHostTransfer.name)
    update_network_loading_e2e()
    log_to_console(string.format("[MB64_TRANSFER] start version=%d name=%s size=%.0f hash=%s", version, basename(gPendingHostTransfer.name), gPendingHostTransfer.size, gPendingHostTransfer.hash), CONSOLE_MESSAGE_INFO)
end

load_selected = function()
    local level = selected_level()
    if level ~= nil then
        gCurrentPath = level.path
    end
    request_level_load(gCurrentPath, "queued")
    gCloseMenuAfterClick = true
end

function gLoaderState.registerModMenu()
    refresh_levels()

    hook_mod_menu_text("MB64 levels")

    for i = 1, #gLevels do
        local levelIndex = i
        gLevelButtonHooks[levelIndex] = hook_mod_menu_button_left(level_menu_label(gLevels[levelIndex]), function()
            select_level(levelIndex)
            sync_level_menu_highlight()
            load_selected()
        end)
        update_level_button_accessory(gLevelButtonHooks[levelIndex], gLevels[levelIndex])
    end

    hook_mod_menu_inputbox("Level directory", gLevelDir, 256, function(newDir)
        gLevelDir = newDir
        refresh_levels()
    end)

    hook_mod_menu_inputbox("Level path", gCurrentPath, 256, function(newPath)
        gCurrentPath = newPath
    end)

    hook_mod_menu_checkbox("Show MB64 debug HUD", gShowDebugHud, function(_, value)
        gShowDebugHud = value
    end)

    hook_mod_menu_checkbox("Show MB64 collision probe", gCollisionDebug, function(_, value)
        gCollisionDebug = value
    end)

    hook_mod_menu_checkbox("Show MB64 object labels", gObjectDebug, function(_, value)
        gObjectDebug = value
    end)

    hook_mod_menu_checkbox("Show MB64 star tracker", gStarTrackerEnabled, function(_, value)
        gStarTrackerEnabled = value
        if mod_storage_save_bool ~= nil then
            mod_storage_save_bool("star_tracker_enabled", value)
        end
        refresh_levels()
        sync_level_menu_highlight()
        refresh_level_button_labels()
    end)

    hook_mod_menu_checkbox("Sort MB64 by completion", gStarTrackerSortByCompletion, function(_, value)
        gStarTrackerSortByCompletion = value
        if mod_storage_save_bool ~= nil then
            mod_storage_save_bool("star_tracker_sort_by_completion", value)
        end
        refresh_levels()
        sync_level_menu_highlight()
        refresh_level_button_labels()
    end)
end

function gLoaderState.tryRegisterModMenu(source)
    if gLoaderState.modMenuRegistered or gLoaderState.modMenuRegistrationAttempted then return end
    if hook_mod_menu_text == nil
        or hook_mod_menu_button_left == nil
        or hook_mod_menu_inputbox == nil
        or hook_mod_menu_checkbox == nil then
        return
    end

    gLoaderState.modMenuRegistrationAttempted = true
    local ok, err = pcall(gLoaderState.registerModMenu)
    if ok then
        gLoaderState.modMenuRegistered = true
    else
        log_to_console("[MB64] mod menu registration failed from " .. tostring(source) .. ": " .. tostring(err), CONSOLE_MESSAGE_ERROR)
    end
end

gLoaderState.tryRegisterModMenu("load")

local function on_mods_loaded()
    gModsReady = true
    gLoaderState.tryRegisterModMenu("mods-loaded")
    register_mb64_music()
    register_mb64_box_contents()
    if gPackagedLevelPath == nil then
        gPackagedLevelPath = packaged_level_path()
    end
    if mb64_get_env("MB64_LEVEL_DIR") == nil then
        gLevelDir = MB64_DISTRIBUTION_LEVEL_DIR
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
    gLoaderState.maybeRequestAutoloadLevel("mods-loaded")
end
hook_event(HOOK_ON_MODS_LOADED, on_mods_loaded)

local function on_sync_valid()
    if is_host_authority() then
        gLoaderState.maybeRequestAutoloadLevel("sync-valid")
        republish_host_level()
    else
        apply_host_level_sync()
    end
end
hook_event(HOOK_ON_SYNC_VALID, on_sync_valid)

local function retry_pending_autoload()
    if gShouldAutoLoad and gQueuedPath ~= nil and gLevelInfo == nil
        and gFrameCount - gQueuedFrame > MB64_QUEUED_LOAD_RETRY_FRAMES then
        gQueuedPath = nil
        gQueuedHostSyncFreshSpawn = false
        gLoaderState.autoLoadRequested = false
    end
    gLoaderState.maybeRequestAutoloadLevel("update")
end
hook_event(HOOK_UPDATE, retry_pending_autoload)

local function on_player_connected()
    republish_host_level()
end
hook_event(HOOK_ON_PLAYER_CONNECTED, on_player_connected)

local function keep_e2e_cheats_enabled()
    if not gE2eGodMode or gPlayerSyncTable[0] == nil then return end
    gPlayerSyncTable[0].godMode = true
    gPlayerSyncTable[0].infiniteLives = true
end
hook_event(HOOK_UPDATE, keep_e2e_cheats_enabled)

local function suppress_vanilla_star_collection_menus()
    if gServerSettings == nil then return end
    if gLevelInfo ~= nil then
        if gSavedStayInLevelAfterStar == nil then
            gSavedStayInLevelAfterStar = gServerSettings.stayInLevelAfterStar
        end
        gServerSettings.stayInLevelAfterStar = 1
        if gBehaviorValues ~= nil then
            if gSavedShowStarDialog == nil then
                gSavedShowStarDialog = gBehaviorValues.ShowStarDialog
            end
            gBehaviorValues.ShowStarDialog = 0
        end
    elseif gSavedStayInLevelAfterStar ~= nil then
        gServerSettings.stayInLevelAfterStar = gSavedStayInLevelAfterStar
        gSavedStayInLevelAfterStar = nil
        if gBehaviorValues ~= nil and gSavedShowStarDialog ~= nil then
            gBehaviorValues.ShowStarDialog = gSavedShowStarDialog
            gSavedShowStarDialog = nil
        end
    end
end
hook_event(HOOK_UPDATE, suppress_vanilla_star_collection_menus)

local function suppress_vanilla_star_collection_dialog()
    if gLevelInfo == nil then return nil end
    return 0
end
hook_event(HOOK_GET_STAR_COLLECTION_DIALOG, suppress_vanilla_star_collection_dialog)

local function read_e2e_focus_file()
    if gE2eFocusFile == nil then return nil, nil end
    local line = nil
    if mb64_e2e_read_focus_file ~= nil then
        line = mb64_e2e_read_focus_file(gE2eFocusFile)
    elseif io ~= nil and io.open ~= nil then
        local file = io.open(gE2eFocusFile, "r")
        if file == nil then return nil, nil end
        line = file:read("*l")
        file:close()
    end
    if line == nil then return nil, nil end

    local target, serial = line:match("^%s*(%S+)%s*(%-?%d*)%s*$")
    if target == nil or target == "" then return nil, nil end
    return target, tonumber(serial) or 0
end

local function read_e2e_focus_request()
    local target, serial = read_e2e_focus_file()
    if target ~= nil then return target, serial end

    if gE2eFocusObjects ~= nil and gE2eFocusObjects ~= "" and gE2eFocusObjects ~= "0" and
        gE2eFocusTarget ~= nil and gE2eFocusTarget ~= "" then
        return gE2eFocusTarget, 0
    end

    return nil, nil
end

local function dispatch_e2e_focus_request()
    local target, serial = read_e2e_focus_request()
    if gE2eFocusDebug and gE2eFocusFile ~= nil and
        gFrameCount - gLastE2eFocusPollDebugFrame > 120 then
        gLastE2eFocusPollDebugFrame = gFrameCount
        local raw = nil
        if mb64_e2e_read_focus_file ~= nil then
            raw = mb64_e2e_read_focus_file(gE2eFocusFile)
        end
        mb64_e2e_focus_log(string.format(
            "poll file=%s raw=%s target=%s serial=%s last=%s/%s",
            tostring(gE2eFocusFile), tostring(raw), tostring(target), tostring(serial),
            tostring(gLastE2eFocusTarget), tostring(gLastE2eFocusSerial)),
            CONSOLE_MESSAGE_INFO)
    end
    if target == nil or target == "" or
        (target == gLastE2eFocusTarget and serial == gLastE2eFocusSerial) then
        if gE2eFocusDebug and target == nil and gE2eFocusFile ~= nil and
            gFrameCount - gLastE2eFocusEmptyPollFrame > 120 then
            gLastE2eFocusEmptyPollFrame = gFrameCount
            local raw = nil
            if mb64_e2e_read_focus_file ~= nil then
                raw = mb64_e2e_read_focus_file(gE2eFocusFile)
            end
            mb64_e2e_focus_log(string.format("poll-empty file=%s raw=%s",
                tostring(gE2eFocusFile), tostring(raw)), CONSOLE_MESSAGE_INFO)
        end
        return
    end

    if mb64_e2e_request_focus == nil then
        if gFrameCount - gLastE2eFocusDispatchWarningFrame > 60 then
            gLastE2eFocusDispatchWarningFrame = gFrameCount
            mb64_e2e_focus_log(string.format("missing mb64_e2e_request_focus target=%s serial=%d file=%s",
                tostring(target), tonumber(serial) or 0, tostring(gE2eFocusFile)), CONSOLE_MESSAGE_ERROR)
        end
        return
    end

    gLastE2eFocusTarget = target
    gLastE2eFocusSerial = serial
    mb64_e2e_focus_log(string.format("dispatch target=%s serial=%d", target, tonumber(serial) or 0), CONSOLE_MESSAGE_INFO)
    if target == "e2e-idle" and mb64_e2e_clear_focus ~= nil then
        mb64_e2e_clear_focus()
    elseif target == "gameplay" and mb64_e2e_release_focus_to_gameplay ~= nil then
        mb64_e2e_release_focus_to_gameplay()
    else
        mb64_e2e_request_focus(target, serial)
    end
end

local function set_vec3f(vec, x, y, z)
    if vec == nil then return end
    vec.x = x
    vec.y = y
    vec.z = z
end

local function start_lua_camera_spin_once()
    gE2eCameraSpinActive = true
    gE2eCameraSpinProgress = 0
    gE2eCameraSpinYaw = 0
    log_to_console("[MB64_E2E] lua camera spin received", CONSOLE_MESSAGE_INFO)
end

local function update_lua_camera_spin()
    if not gE2eCameraSpinActive then return end

    local m = gMarioStates[0]
    if m == nil then return end

    if gE2eCameraSpinProgress < MB64_E2E_CAMERA_SPIN_MAX then
        local remaining = MB64_E2E_CAMERA_SPIN_MAX - gE2eCameraSpinProgress
        local yawStep = gE2eCameraSpinStep
        if remaining < yawStep then yawStep = remaining end
        gE2eCameraSpinYaw = (gE2eCameraSpinYaw + yawStep) & 0xFFFF
        gE2eCameraSpinProgress = gE2eCameraSpinProgress + yawStep
    elseif not gE2eCameraSpinContinuous then
        gE2eCameraSpinActive = false
        if camera_unfreeze ~= nil then camera_unfreeze() end
        return
    end

    local radius = 950.0
    local focusX = m.pos.x
    local focusY = m.pos.y + 140.0
    local focusZ = m.pos.z
    local posX = focusX + sins(gE2eCameraSpinYaw) * radius
    local posY = focusY + 360.0
    local posZ = focusZ + coss(gE2eCameraSpinYaw) * radius
    local yaw = (gE2eCameraSpinYaw + 0x8000) & 0xFFFF

    if m.area ~= nil and m.area.camera ~= nil then
        set_vec3f(m.area.camera.focus, focusX, focusY, focusZ)
        set_vec3f(m.area.camera.pos, posX, posY, posZ)
        m.area.camera.yaw = yaw
        m.area.camera.nextYaw = yaw
    end
    set_vec3f(gLakituState.focus, focusX, focusY, focusZ)
    set_vec3f(gLakituState.pos, posX, posY, posZ)
    set_vec3f(gLakituState.curFocus, focusX, focusY, focusZ)
    set_vec3f(gLakituState.curPos, posX, posY, posZ)
    set_vec3f(gLakituState.goalFocus, focusX, focusY, focusZ)
    set_vec3f(gLakituState.goalPos, posX, posY, posZ)
    gLakituState.yaw = yaw
    gLakituState.nextYaw = yaw
    if skip_camera_interpolation ~= nil then skip_camera_interpolation() end
    if camera_freeze ~= nil then camera_freeze() end
end

local function maybe_start_peer_death_plane_probe(source)
    if gPeerDeathPlaneProbe and not gPeerDeathPlaneProbeStarted and gFrameCount < gPeerDeathPlaneProbeEarliestFrame then
        return
    end
    if gPeerDeathPlaneProbe
        and not gPeerDeathPlaneProbeStarted
        and not is_host_authority()
        and not gNetworkLoadingActive
        and gLevelInfo ~= nil
        and mb64_e2e_start_death_plane_probe ~= nil then
        local expected = mb64_normalized_level_stem(gPeerDeathPlaneProbeLevel or "")
        local actual = mb64_normalized_level_stem(gCurrentPath or "")
        if expected == "" or actual:find(expected, 1, true) ~= nil then
            gPeerDeathPlaneProbeStarted = true
            mb64_multiplayer_log(string.format("role=client event=peer-death-plane-probe-start source=%s path=%s", source or "unknown", gCurrentPath))
            mb64_e2e_start_death_plane_probe()
        else
            if gFrameCount - gPeerDeathPlaneProbeLastSkipFrame > 30 then
                gPeerDeathPlaneProbeLastSkipFrame = gFrameCount
                mb64_multiplayer_log(string.format("role=client event=peer-death-plane-probe-skip source=%s reason=level-mismatch expected=%s actual=%s", source or "unknown", expected, actual))
            end
        end
    end
end

local function update_selector()
    gFrameCount = gFrameCount + 1
    if not gE2eFocusConfigLogged and gE2eHudEnabled then
        gE2eFocusConfigLogged = true
        mb64_e2e_focus_log(string.format(
            "config file=%s env_target=%s objects=%s read_binding=%s request_binding=%s",
            tostring(gE2eFocusFile), tostring(gE2eFocusTarget), tostring(gE2eFocusObjects),
            tostring(mb64_e2e_read_focus_file ~= nil), tostring(mb64_e2e_request_focus ~= nil)), CONSOLE_MESSAGE_INFO)
    end
    if gCloseMenuAfterClick then
        gCloseMenuAfterClick = false
        if mb64_close_active_menu ~= nil then
            mb64_close_active_menu()
        end
    end
    update_selector_shortcut()
    maybe_start_peer_death_plane_probe("update")
    dispatch_e2e_focus_request()
    if gE2eCommandFile ~= nil and mb64_e2e_read_command ~= nil then
        local command = mb64_e2e_read_command()
        if command ~= nil then
            command = command:gsub("^%s+", ""):gsub("%s+$", "")
            if command ~= "" and command ~= gLastE2eCommand then
                gLastE2eCommand = command
                log_to_console(string.format("[MB64_E2E_COMMAND] role=%s command=%s", is_host_authority() and "host" or "client", command), CONSOLE_MESSAGE_INFO)
                local path = command:match("^load:(.+)$")
                if path ~= nil and path ~= "" then
                    if not request_level_load(path, "queued") then
                        gLastE2eCommand = ""
                    end
                elseif command == "selector" then
                    acknowledge_menu_selector("command")
                elseif command == "selector-load" or command:match("^selector%-load:") ~= nil then
                    refresh_levels()
                    sync_level_menu_highlight()
                    load_selected()
                elseif command == "pause-screen" or command:match("^pause%-screen:") ~= nil then
                    if mb64_e2e_open_pause_screen ~= nil then
                        mb64_e2e_open_pause_screen()
                    elseif game_pause ~= nil then
                        game_pause()
                    end
                elseif command == "unpause-screen" or command:match("^unpause%-screen:") ~= nil then
                    if mb64_e2e_close_pause_screen ~= nil then
                        mb64_e2e_close_pause_screen()
                    elseif game_unpause ~= nil then
                        game_unpause()
                    end
                elseif command == "close-menu" or command:match("^close%-menu:") ~= nil then
                    if mb64_close_active_menu ~= nil then
                        mb64_close_active_menu()
                    end
                elseif command == "camera-spin-once" or command:match("^camera%-spin%-once:") ~= nil then
                    start_lua_camera_spin_once()
                elseif command == "pose-log" and mb64_e2e_debug_pose_log_once ~= nil then
                    mb64_e2e_debug_pose_log_once()
                elseif command:match("^pose%-replay:") ~= nil and mb64_e2e_debug_pose_replay ~= nil then
                    local token = command:match("^pose%-replay:(.+)$")
                    if token ~= nil and token ~= "" then
                        mb64_e2e_debug_pose_replay(token)
                    end
                elseif command:match("^traversal%-nudge") ~= nil and mb64_e2e_start_traversal_nudge ~= nil then
                    mb64_e2e_start_traversal_nudge()
                elseif command:match("^death%-respawn%-probe") ~= nil and mb64_e2e_start_death_respawn_probe ~= nil then
                    mb64_e2e_start_death_respawn_probe()
                elseif command:match("^lives%-game%-over%-probe") ~= nil and mb64_e2e_start_lives_game_over_probe ~= nil then
                    mb64_e2e_start_lives_game_over_probe()
                elseif command:match("^death%-state%-reset%-probe") ~= nil and mb64_e2e_start_death_state_reset_probe ~= nil then
                    mb64_e2e_start_death_state_reset_probe()
                elseif command:match("^level%-fresh%-spawn%-probe") ~= nil and mb64_e2e_start_level_fresh_spawn_probe ~= nil then
                    mb64_e2e_start_level_fresh_spawn_probe()
                elseif command:match("^quicksand%-death%-probe") ~= nil and mb64_e2e_start_quicksand_death_probe ~= nil then
                    mb64_e2e_start_quicksand_death_probe()
                elseif command:match("^material%-surfaces%-probe") ~= nil and mb64_e2e_start_material_surfaces_probe ~= nil then
                    mb64_e2e_start_material_surfaces_probe()
                elseif command:match("^death%-plane%-probe") ~= nil and mb64_e2e_start_death_plane_probe ~= nil then
                    mb64_e2e_start_death_plane_probe()
                elseif command:match("^death%-bubble%-probe") ~= nil and mb64_e2e_start_death_bubble_probe ~= nil then
                    mb64_e2e_start_death_bubble_probe()
                elseif command:match("^fence%-ground%-probe") ~= nil and mb64_e2e_start_fence_ground_probe ~= nil then
                    mb64_e2e_start_fence_ground_probe()
                elseif command:match("^fence%-barrier%-probe") ~= nil and mb64_e2e_start_fence_barrier_probe ~= nil then
                    mb64_e2e_start_fence_barrier_probe()
                elseif command:match("^level%-bounds%-probe") ~= nil and mb64_e2e_start_level_bounds_probe ~= nil then
                    mb64_e2e_start_level_bounds_probe()
                elseif command:match("^bars%-vanish%-cap%-probe") ~= nil and mb64_e2e_start_bars_vanish_cap_probe ~= nil then
                    mb64_e2e_start_bars_vanish_cap_probe()
                elseif command:match("^bottom%-collision%-probe") ~= nil and mb64_e2e_start_bottom_collision_probe ~= nil then
                    mb64_e2e_start_bottom_collision_probe()
                elseif command:match("^water%-behavior%-probe") ~= nil and mb64_e2e_start_water_behavior_probe ~= nil then
                    mb64_e2e_start_water_behavior_probe()
                elseif command:match("^blue%-coin%-switch%-probe") ~= nil and mb64_e2e_start_blue_coin_switch_probe ~= nil then
                    mb64_e2e_start_blue_coin_switch_probe()
                elseif command:match("^mr%-i%-loot%-probe") ~= nil and mb64_e2e_start_mr_i_loot_probe ~= nil then
                    mb64_e2e_start_mr_i_loot_probe()
                elseif command:match("^big%-chill%-bully%-knockback%-probe") ~= nil and mb64_e2e_start_big_chill_bully_knockback_probe ~= nil then
                    mb64_e2e_start_big_chill_bully_knockback_probe()
                elseif command:match("^big%-bully%-wall%-hit%-probe") ~= nil and mb64_e2e_start_big_bully_wall_hit_probe ~= nil then
                    mb64_e2e_start_big_bully_wall_hit_probe()
                elseif command:match("^red%-coin%-ui%-probe") ~= nil and mb64_e2e_start_red_coin_ui_probe ~= nil then
                    mb64_e2e_start_red_coin_ui_probe()
                elseif command:match("^sign%-dialog%-probe") ~= nil and mb64_e2e_start_sign_dialog_probe ~= nil then
                    mb64_e2e_start_sign_dialog_probe()
                elseif command:match("^red%-coin%-star%-probe") ~= nil and mb64_e2e_start_red_coin_star_probe ~= nil then
                    mb64_e2e_start_red_coin_star_probe()
                elseif command:match("^koopa%-reward%-star%-probe") ~= nil and mb64_e2e_start_koopa_reward_star_probe ~= nil then
                    mb64_e2e_start_koopa_reward_star_probe()
                elseif command:match("^lakitu%-throw%-probe") ~= nil and mb64_e2e_start_lakitu_throw_probe ~= nil then
                    mb64_e2e_start_lakitu_throw_probe()
                elseif command:match("^secret%-star%-probe") ~= nil and mb64_e2e_start_secret_star_probe ~= nil then
                    mb64_e2e_start_secret_star_probe()
                elseif command:match("^star%-collection%-probe") ~= nil and mb64_e2e_start_star_collection_probe ~= nil then
                    mb64_e2e_start_star_collection_probe()
                elseif command:match("^network%-probes%-stop") ~= nil and mb64_e2e_stop_network_probes ~= nil then
                    mb64_e2e_stop_network_probes()
                elseif command:match("^network%-probes") ~= nil and mb64_e2e_start_network_probes ~= nil then
                    mb64_e2e_start_network_probes()
                elseif command:match("^all%-stars%-exit%-prompt%-probe") ~= nil and mb64_e2e_start_all_stars_exit_prompt_probe ~= nil then
                    mb64_e2e_start_all_stars_exit_prompt_probe()
                elseif command:match("^purple%-switch%-hidden%-box%-probe") ~= nil and mb64_e2e_start_purple_switch_hidden_box_probe ~= nil then
                    mb64_e2e_start_purple_switch_hidden_box_probe()
                elseif command:match("^exclamation%-box%-content%-probe") ~= nil and mb64_e2e_start_exclamation_box_content_probe ~= nil then
                    mb64_e2e_start_exclamation_box_content_probe()
                elseif command:match("^noteblock%-bounce%-probe") ~= nil and mb64_e2e_start_noteblock_bounce_probe ~= nil then
                    mb64_e2e_start_noteblock_bounce_probe()
                elseif command:match("^conveyor%-motion%-probe") ~= nil and mb64_e2e_start_conveyor_motion_probe ~= nil then
                    mb64_e2e_start_conveyor_motion_probe()
                elseif command:match("^breakable%-secret%-trigger%-probe") ~= nil and mb64_e2e_start_breakable_secret_trigger_probe ~= nil then
                    mb64_e2e_start_breakable_secret_trigger_probe()
                elseif command:match("^woodplat%-collision%-child%-probe:water") ~= nil and mb64_e2e_start_woodplat_water_probe ~= nil then
                    mb64_e2e_start_woodplat_water_probe()
                elseif command:match("^woodplat%-collision%-child%-probe") ~= nil and mb64_e2e_start_woodplat_collision_child_probe ~= nil then
                    mb64_e2e_start_woodplat_collision_child_probe()
                elseif command:match("^showrunner%-child%-probe") ~= nil and mb64_e2e_start_showrunner_child_probe ~= nil then
                    mb64_e2e_start_showrunner_child_probe()
                elseif command:match("^pole%-climb%-probe") ~= nil and mb64_e2e_start_pole_climb_probe ~= nil then
                    mb64_e2e_start_pole_climb_probe()
                elseif command:match("^flat%-seam%-probe") ~= nil and mb64_e2e_start_flat_seam_probe ~= nil then
                    mb64_e2e_start_flat_seam_probe()
                elseif command:match("^walk%-off%-cliff%-probe") ~= nil and mb64_e2e_start_walk_off_cliff_probe ~= nil then
                    mb64_e2e_start_walk_off_cliff_probe()
                elseif command:match("^spire%-spawn%-back%-cliff%-probe") ~= nil and mb64_e2e_start_spire_spawn_back_cliff_probe ~= nil then
                    mb64_e2e_start_spire_spawn_back_cliff_probe()
                elseif command:match("^cliff%-audit") ~= nil and mb64_e2e_start_cliff_audit ~= nil then
                    mb64_e2e_start_cliff_audit()
                elseif command:match("^seam%-audit") ~= nil and mb64_e2e_start_seam_audit ~= nil then
                    local audit_id = tonumber(command:match("^seam%-audit:(%-?%d+)$")) or -1
                    mb64_e2e_start_seam_audit(audit_id)
                elseif command:match("^spire%-spawn%-bridge%-seam%-probe") ~= nil and mb64_e2e_start_spire_spawn_bridge_seam_probe ~= nil then
                    mb64_e2e_start_spire_spawn_bridge_seam_probe()
                elseif command:match("^spire%-spawn%-bridge%-seam%-visual") ~= nil and mb64_e2e_start_spire_spawn_bridge_seam_visual ~= nil then
                    mb64_e2e_start_spire_spawn_bridge_seam_visual()
                end
            end
        end
    end
end
hook_event(HOOK_UPDATE, update_selector)
hook_event(HOOK_UPDATE, update_lua_camera_spin)

apply_host_level_sync = function()
    if is_host_authority() or not gModsReady then return end
    if gFrameCount - gLastHostSyncProbeFrame < 30 then return end
    gLastHostSyncProbeFrame = gFrameCount
    local version = tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0
    if version <= 0 or version == gAppliedHostLevelVersion then return end

    local hostPath = gGlobalSyncTable.mb64ActiveLevelPath or ""
    local hostName = gGlobalSyncTable.mb64ActiveLevelName or ""
    local hostSize = tonumber(gGlobalSyncTable.mb64ActiveLevelSize) or 0
    local hostHash = gGlobalSyncTable.mb64ActiveLevelHash or ""
    if hostPath == "" and hostName == "" then return end

    if hostSize <= 0 or hostHash == "" then
        request_host_synced_load(resolve_host_level_path(hostPath, hostName), version)
        return
    end
    begin_host_level_transfer(version, hostPath, hostName, hostSize, hostHash)
end
hook_event(HOOK_UPDATE, apply_host_level_sync)
hook_on_sync_table_change(gGlobalSyncTable, "mb64ActiveLevelVersion", 0, function()
    apply_host_level_sync()
end)

local function update_host_level_transfer()
    if is_host_authority() or gPendingHostTransfer == nil then return end
    if gPendingHostTransfer.nextOffset >= gPendingHostTransfer.size then return end
    if gPendingHostTransfer.requestedOffset == gPendingHostTransfer.nextOffset
        and gFrameCount - gPendingHostTransfer.requestFrame < 30 then return end

    gPendingHostTransfer.requestedOffset = gPendingHostTransfer.nextOffset
    gPendingHostTransfer.requestFrame = gFrameCount
    network_send(true, {
        id = MB64_PACKET_LEVEL_REQUEST,
        version = gPendingHostTransfer.version,
        name = gPendingHostTransfer.name,
        hash = gPendingHostTransfer.hash,
        size = gPendingHostTransfer.size,
        offset = gPendingHostTransfer.nextOffset,
    })
end
hook_event(HOOK_UPDATE, update_host_level_transfer)

function gLoaderState.applyHostStarMask(source)
    if is_host_authority() or mb64_set_collected_star_mask == nil then return end
    local version = tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0
    if version <= 0 then return end
    local mask = gLoaderState.hostSyncedStarMask()
    if gLoaderState.currentCollectedStarMask() == mask then return end

    mb64_set_collected_star_mask(mask)
    gLoadedStarMask = mask
    if gLevelInfo ~= nil then
        gLevelInfo.collected_star_mask = mask
        gLevelInfo.collected_stars = star_mask_count(mask)
    end
    mb64_multiplayer_log(string.format(
        "role=client event=star-mask-applied source=%s version=%d mask=%s",
        tostring(source or "sync"), version, mask))
end

hook_on_sync_table_change(gGlobalSyncTable, "mb64CollectedStarMaskVersion", 0, function()
    gLoaderState.applyHostStarMask("mask-version")
end)
hook_on_sync_table_change(gGlobalSyncTable, "mb64CollectedStarMask", 0, function()
    gLoaderState.applyHostStarMask("mask")
end)

local function on_host_level_packet(data)
    if data == nil then return end
    local id = tonumber(data.id) or 0
    if id == MB64_PACKET_LEVEL_REQUEST then
        if not is_host_authority() then return end
        local version = tonumber(data.version) or 0
        local offset = tonumber(data.offset) or 0
        if version ~= (tonumber(gGlobalSyncTable.mb64ActiveLevelVersion) or 0) then return end
        if tostring(data.hash or "") ~= tostring(gGlobalSyncTable.mb64ActiveLevelHash or "") then return end
        if tonumber(data.size) ~= tonumber(gGlobalSyncTable.mb64ActiveLevelSize) then return end
        if mb64_level_read_chunk == nil then return end
        local chunk = mb64_level_read_chunk(gCurrentPath, offset, MB64_TRANSFER_CHUNK_SIZE)
        if chunk == nil or #chunk == 0 then return end
        network_send_bytestring(true, string.pack(
            "<I2I4I4I4c16s2",
            MB64_PACKET_LEVEL_CHUNK,
            version,
            offset,
            tonumber(gGlobalSyncTable.mb64ActiveLevelSize) or 0,
            tostring(gGlobalSyncTable.mb64ActiveLevelHash or ""),
            chunk
        ))
    end
end
hook_event(HOOK_ON_PACKET_RECEIVE, on_host_level_packet)

local function on_host_level_bytestring(bytestring)
    if is_host_authority() or gPendingHostTransfer == nil then return end
    local ok, id, version, offset, size, hash, chunk = pcall(function()
        return string.unpack("<I2I4I4I4c16s2", bytestring)
    end)
    if not ok then return end
    if tonumber(id) ~= MB64_PACKET_LEVEL_CHUNK then return end
    if tonumber(version) ~= gPendingHostTransfer.version then return end
    if tostring(hash or "") ~= gPendingHostTransfer.hash then return end
    if tonumber(size) ~= gPendingHostTransfer.size then return end
    if tonumber(offset) ~= gPendingHostTransfer.nextOffset then return end
    if type(chunk) ~= "string" or chunk == "" then return end
    if mb64_level_write_chunk == nil then return end

    local written = mb64_level_write_chunk(gPendingHostTransfer.name, gPendingHostTransfer.hash, gPendingHostTransfer.size, gPendingHostTransfer.nextOffset, chunk)
    if written == nil then
        gLoadStatus = "FAILED host level chunk " .. basename(gPendingHostTransfer.name)
        leave_network_loading(gPendingHostTransfer.version)
        return
    end
    gPendingHostTransfer.nextOffset = gPendingHostTransfer.nextOffset + #chunk
    gPendingHostTransfer.requestedOffset = -1
    gLoadStatus = string.format("downloading %s %.0f/%.0f", basename(gPendingHostTransfer.name), gPendingHostTransfer.nextOffset, gPendingHostTransfer.size)
    update_network_loading_e2e()
        if written.complete then
            local loadedPath = written.path or gPendingHostTransfer.path
            local transferVersion = gPendingHostTransfer.version
            log_to_console(string.format("[MB64_TRANSFER] complete version=%d path=%s size=%.0f hash=%s", transferVersion, loadedPath, gPendingHostTransfer.size, gPendingHostTransfer.hash), CONSOLE_MESSAGE_INFO)
            gPendingHostTransfer = nil
            request_host_synced_load(loadedPath, transferVersion)
        end
end
hook_event(HOOK_ON_PACKET_BYTESTRING_RECEIVE, on_host_level_bytestring)

local function update_input_debug()
    if not gInputDebug then return end
    local m = gMarioStates[0]
    if m == nil or m.controller == nil then return end
    local pressed = tonumber(m.controller.buttonPressed) or 0
    local down = tonumber(m.controller.buttonDown) or 0
    local interesting = START_BUTTON | Z_TRIG | L_TRIG | R_TRIG
    if (pressed & interesting) == 0 and (down & interesting) == 0 then return end
    local frame = get_global_timer()
    local signature = string.format("%04X:%04X:%08X", pressed, down, tonumber(m.action) or 0)
    if signature == gLastInputDebugSignature and frame - gLastInputDebugFrame < 30 then return end
    gLastInputDebugSignature = signature
    gLastInputDebugFrame = frame
    log_to_console(string.format(
        "[MB64_INPUT] frame=%d pressed=0x%04X down=0x%04X start=%d z=%d l=%d r=%d action=0x%08X paused=%s",
        frame,
        pressed,
        down,
        (pressed & START_BUTTON) ~= 0 and 1 or 0,
        (down & Z_TRIG) ~= 0 and 1 or 0,
        (down & L_TRIG) ~= 0 and 1 or 0,
        (down & R_TRIG) ~= 0 and 1 or 0,
        tonumber(m.action) or 0,
        tostring(is_game_paused())
    ), CONSOLE_MESSAGE_INFO)
end
hook_event(HOOK_UPDATE, update_input_debug)

local function refresh_queued_load_status()
    if gQueuedPath == nil then return end
    if gFrameCount - gQueuedFrame < 8 then return end
    local info = mb64_get_loaded_level_info()
    if info == nil then return end
    gLevelInfo = info
    if gStarTrackerEnabled then
        local starKey = star_storage_key_for_path(gQueuedPath)
        if starKey ~= nil then
            gLoadedStarStorageKey = starKey
            gLoadedStarMask = normalize_star_mask(info.collected_star_mask)
        end
    end
    gLoadStatus = "loaded " .. basename(gQueuedPath)
    restore_mb64_cap_music()
    publish_host_level(gQueuedPath)
    if gQueuedHostSyncFreshSpawn then
        gLoaderState.applyHostStarMask("queued-load-complete")
        local np = gNetworkPlayers[0]
        local level = np ~= nil and np.currLevelNum or LEVEL_BOB
        local area = np ~= nil and np.currAreaIndex or 1
        local act = np ~= nil and np.currActNum or 1
        mb64_multiplayer_log(string.format("role=client event=loaded path=%s objects=%.0f", gQueuedPath, tonumber(info.objects or 0) or 0))
        if warp_to_level ~= nil then
            warp_to_level(level, area, act)
            mb64_multiplayer_log(string.format("role=client event=fresh-spawn-request level=%d area=%d act=%d", level, area, act))
            gPeerDeathPlaneProbeEarliestFrame = gFrameCount + 90
        end
    end
    gQueuedPath = nil
    gQueuedHostSyncFreshSpawn = false
    leave_network_loading(nil)
    maybe_start_peer_death_plane_probe("queued-load-complete")
end
hook_event(HOOK_UPDATE, refresh_queued_load_status)

local function update_star_tracker_progress()
    if not gStarTrackerEnabled or gLevelInfo == nil then return end
    if gLoadedStarStorageKey == nil then
        gLoadedStarStorageKey = star_storage_key_for_path(gCurrentPath)
    end
    if gLoadedStarStorageKey == nil then return end
    local info = mb64_get_loaded_level_info ~= nil and mb64_get_loaded_level_info() or nil
    if info == nil then return end
    local mask = normalize_star_mask(info.collected_star_mask or (mb64_get_collected_star_mask ~= nil and mb64_get_collected_star_mask() or nil))
    gLoaderState.publishHostStarMask(mask)
    if mask == gLoadedStarMask then return end
    gLoadedStarMask = mask
    if mod_storage_save ~= nil then
        mod_storage_save(gLoadedStarStorageKey, mask)
    end
    refresh_levels()
    sync_level_menu_highlight()
    refresh_level_button_labels()
end
hook_event(HOOK_UPDATE, update_star_tracker_progress)

function gLoaderState.fmtNum(n)
    return string.format("%.0f", tonumber(n) or 0)
end

function gLoaderState.collisionProbeBlocked(probe)
    if probe == nil then return false end
    local intended = tonumber(probe.intendedMag) or 0
    local speed = math.abs(tonumber(probe.forwardVel) or 0)
    local walls = tonumber(probe.wallCount) or 0
    local pushX = math.abs(tonumber(probe.wallPushX) or 0)
    local pushZ = math.abs(tonumber(probe.wallPushZ) or 0)
    return (intended > 12 and speed < 2 and walls > 0)
        or (pushX + pushZ > 0.5)
end

function gLoaderState.updateCollisionStuckLogging(probe)
    if probe == nil then return end
    local frame = tonumber(probe.frame) or 0
    local intended = tonumber(probe.intendedMag) or 0
    local speed = math.abs(tonumber(probe.forwardVel) or 0)
    if intended <= 12 then
        gCollisionStuckStartFrame = nil
        return
    end

    local x = tonumber(probe.x) or 0
    local z = tonumber(probe.z) or 0
    if gCollisionStuckStartFrame == nil or speed > 3 then
        gCollisionStuckStartFrame = frame
        gCollisionStuckStartX = x
        gCollisionStuckStartZ = z
        return
    end

    local dx = x - gCollisionStuckStartX
    local dz = z - gCollisionStuckStartZ
    local moved = math.sqrt(dx * dx + dz * dz)
    if frame - gCollisionStuckStartFrame < 20 or moved > 20 then return end
    if frame - gCollisionStuckLastLogFrame < 30 then return end
    gCollisionStuckLastLogFrame = frame
    log_to_console("MB64_COLLISION_STUCK " .. gLoaderState.collisionDebugLine(probe), CONSOLE_MESSAGE_INFO)
end

function gLoaderState.collisionProbeSignature(probe)
    if probe == nil then return "" end
    local wall = (probe.walls or {})[1] or (probe.aheadWalls or {})[1] or {}
    return string.format("%d:%d:%d:%s:%s:%s:%s:%s:%s:%s:%s",
        tonumber(probe.gridX) or -1,
        tonumber(probe.gridY) or -1,
        tonumber(probe.gridZ) or -1,
        tostring(probe.wallCount or 0),
        tostring(probe.aheadWallCount or 0),
        gLoaderState.fmtNum(probe.aheadWallDistance),
        tostring(wall.type or "none"),
        tostring(wall.v1x or "none"),
        tostring(wall.v1y or "none"),
        tostring(wall.v1z or "none"),
        tostring(wall.object and "object" or "terrain"))
end

function gLoaderState.collisionDebugLine(probe)
    if probe == nil then return "MB64 COLLISION PROBE UNAVAILABLE" end
    local walls = probe.walls or {}
    local aheadWalls = probe.aheadWalls or {}
    local wall = walls[1] or aheadWalls[1] or {}
    local floor = probe.floor or {}
    return string.format(
        "MB64_COLLISION frame=%d pos=(%s,%s,%s) grid=(%d,%d,%d) tile=(type=%s mat=%s rot=%s solid=%s) floor=(y=%s type=%s n=%.3f,%.3f,%.3f) walls=%d ahead=(walls=%d dist=%s probe=%s,%s,%s push=%.1f,%.1f yaw=%d dir=%.3f,%.3f) blocker=(type=%s obj=%s n=%.3f,%.3f,%.3f source=%s,%s,%s closest=%s,%s,%s gap=%s plane=%s v1=%s,%s,%s v2=%s,%s,%s v3=%s,%s,%s) push=(%.1f,%.1f) action=%08X input=%.1f speed=%.1f",
        tonumber(probe.frame) or 0,
        gLoaderState.fmtNum(probe.x), gLoaderState.fmtNum(probe.y), gLoaderState.fmtNum(probe.z),
        tonumber(probe.gridX) or -1,
        tonumber(probe.gridY) or -1,
        tonumber(probe.gridZ) or -1,
        tostring(probe.tileType or "none"),
        tostring(probe.tileResolvedMat or probe.tileMat or "none"),
        tostring(probe.tileRot or "none"),
        probe.tileSolid and "Y" or "N",
        gLoaderState.fmtNum(probe.floorY),
        tostring(floor.type or "none"),
        tonumber(floor.nx) or 0,
        tonumber(floor.ny) or 0,
        tonumber(floor.nz) or 0,
        tonumber(probe.wallCount) or 0,
        tonumber(probe.aheadWallCount) or 0,
        gLoaderState.fmtNum(probe.aheadWallDistance),
        gLoaderState.fmtNum(probe.aheadProbeX), gLoaderState.fmtNum(probe.aheadProbeY), gLoaderState.fmtNum(probe.aheadProbeZ),
        tonumber(probe.aheadWallPushX) or 0,
        tonumber(probe.aheadWallPushZ) or 0,
        tonumber(probe.probeYaw) or 0,
        tonumber(probe.probeDirX) or 0,
        tonumber(probe.probeDirZ) or 0,
        tostring(wall.type or "none"),
        wall.object and "Y" or "N",
        tonumber(wall.nx) or 0,
        tonumber(wall.ny) or 0,
        tonumber(wall.nz) or 0,
        gLoaderState.fmtNum(probe.blockerSourceX), gLoaderState.fmtNum(probe.blockerSourceY), gLoaderState.fmtNum(probe.blockerSourceZ),
        gLoaderState.fmtNum(probe.blockerClosestX), gLoaderState.fmtNum(probe.blockerClosestY), gLoaderState.fmtNum(probe.blockerClosestZ),
        gLoaderState.fmtNum(probe.blockerGap), gLoaderState.fmtNum(probe.blockerPlaneOffset),
        gLoaderState.fmtNum(wall.v1x), gLoaderState.fmtNum(wall.v1y), gLoaderState.fmtNum(wall.v1z),
        gLoaderState.fmtNum(wall.v2x), gLoaderState.fmtNum(wall.v2y), gLoaderState.fmtNum(wall.v2z),
        gLoaderState.fmtNum(wall.v3x), gLoaderState.fmtNum(wall.v3y), gLoaderState.fmtNum(wall.v3z),
        tonumber(probe.wallPushX) or 0,
        tonumber(probe.wallPushZ) or 0,
        tonumber(probe.action) or 0,
        tonumber(probe.intendedMag) or 0,
        tonumber(probe.forwardVel) or 0)
end

function gLoaderState.updateCollisionDebugLogging()
    if not gCollisionDebug or mb64_get_collision_probe == nil then return end
    local probe = mb64_get_collision_probe()
    if probe == nil then return end
    local frame = tonumber(probe.frame) or 0
    local hasWall = (tonumber(probe.wallCount) or 0) > 0
    local hasAheadWall = (tonumber(probe.aheadWallCount) or 0) > 0
    gLoaderState.updateCollisionStuckLogging(probe)
    if not hasWall and not hasAheadWall and not gLoaderState.collisionProbeBlocked(probe) then return end
    local signature = gLoaderState.collisionProbeSignature(probe)
    if signature == gLastCollisionDebugSignature and frame - gLastCollisionDebugLogFrame < COLLISION_LOG_INTERVAL_FRAMES then return end
    gLastCollisionDebugSignature = signature
    gLastCollisionDebugLogFrame = frame
    log_to_console(gLoaderState.collisionDebugLine(probe), CONSOLE_MESSAGE_INFO)
end
hook_event(HOOK_UPDATE, gLoaderState.updateCollisionDebugLogging)

function gLoaderState.renderTextPanel(lines, x, y, scale, lineH)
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

function gLoaderState.screenPoint(x, y, z)
    local out = { x = 0, y = 0, z = 0 }
    if not djui_hud_world_pos_to_screen_pos({ x = x, y = y, z = z }, out) then
        return nil
    end
    return out
end

function gLoaderState.renderProjectedLine(a, b, r, g, bl, alpha, size)
    if a == nil or b == nil then return end
    djui_hud_set_color(r, g, bl, alpha)
    djui_hud_render_line(a.x, a.y, b.x, b.y, size)
    djui_hud_set_rotation(0, 0, 0)
end

function gLoaderState.renderSurfaceEdges(surface, r, g, b, alpha, size)
    if surface == nil or surface.v1x == nil then return false end
    local p1 = gLoaderState.screenPoint(surface.v1x, surface.v1y, surface.v1z)
    local p2 = gLoaderState.screenPoint(surface.v2x, surface.v2y, surface.v2z)
    local p3 = gLoaderState.screenPoint(surface.v3x, surface.v3y, surface.v3z)
    gLoaderState.renderProjectedLine(p1, p2, r, g, b, alpha, size)
    gLoaderState.renderProjectedLine(p2, p3, r, g, b, alpha, size)
    gLoaderState.renderProjectedLine(p3, p1, r, g, b, alpha, size)
    return p1 ~= nil or p2 ~= nil or p3 ~= nil
end

function gLoaderState.renderSurfaceNormal(surface, r, g, b, alpha)
    if surface == nil or surface.v1x == nil or surface.nx == nil then return end
    local cx = ((tonumber(surface.v1x) or 0) + (tonumber(surface.v2x) or 0) + (tonumber(surface.v3x) or 0)) / 3
    local cy = ((tonumber(surface.v1y) or 0) + (tonumber(surface.v2y) or 0) + (tonumber(surface.v3y) or 0)) / 3
    local cz = ((tonumber(surface.v1z) or 0) + (tonumber(surface.v2z) or 0) + (tonumber(surface.v3z) or 0)) / 3
    local p1 = gLoaderState.screenPoint(cx, cy, cz)
    local p2 = gLoaderState.screenPoint(cx + (tonumber(surface.nx) or 0) * 120, cy + (tonumber(surface.ny) or 0) * 120, cz + (tonumber(surface.nz) or 0) * 120)
    gLoaderState.renderProjectedLine(p1, p2, r, g, b, alpha, COLLISION_LINE_SIZE + 1)
end

function gLoaderState.renderSurfaceCross(surface, r, g, b, alpha)
    if surface == nil or surface.v1x == nil then return end
    local cx = ((tonumber(surface.v1x) or 0) + (tonumber(surface.v2x) or 0) + (tonumber(surface.v3x) or 0)) / 3
    local cy = ((tonumber(surface.v1y) or 0) + (tonumber(surface.v2y) or 0) + (tonumber(surface.v3y) or 0)) / 3
    local cz = ((tonumber(surface.v1z) or 0) + (tonumber(surface.v2z) or 0) + (tonumber(surface.v3z) or 0)) / 3
    gLoaderState.renderProjectedLine(gLoaderState.screenPoint(cx - 55, cy, cz), gLoaderState.screenPoint(cx + 55, cy, cz), r, g, b, alpha, COLLISION_LINE_SIZE + 2)
    gLoaderState.renderProjectedLine(gLoaderState.screenPoint(cx, cy - 55, cz), gLoaderState.screenPoint(cx, cy + 55, cz), r, g, b, alpha, COLLISION_LINE_SIZE + 2)
end

function gLoaderState.renderWorldCross(x, y, z, r, g, b, alpha, size)
    local half = size or 35
    gLoaderState.renderProjectedLine(gLoaderState.screenPoint(x - half, y, z), gLoaderState.screenPoint(x + half, y, z), r, g, b, alpha, COLLISION_LINE_SIZE + 1)
    gLoaderState.renderProjectedLine(gLoaderState.screenPoint(x, y - half, z), gLoaderState.screenPoint(x, y + half, z), r, g, b, alpha, COLLISION_LINE_SIZE + 1)
    gLoaderState.renderProjectedLine(gLoaderState.screenPoint(x, y, z - half), gLoaderState.screenPoint(x, y, z + half), r, g, b, alpha, COLLISION_LINE_SIZE + 1)
end

function gLoaderState.renderCollisionGeometry(probe)
    if probe == nil then return end
    local floor = probe.floor or {}
    local walls = probe.walls or {}
    local aheadWalls = probe.aheadWalls or {}
    local mx = tonumber(probe.x) or 0
    local my = (tonumber(probe.y) or 0) + 80
    local mz = tonumber(probe.z) or 0
    local px = tonumber(probe.aheadProbeX) or mx
    local py = (tonumber(probe.aheadProbeY) or my) + 80
    local pz = tonumber(probe.aheadProbeZ) or mz
    local cx = tonumber(probe.blockerClosestX)
    local cy = tonumber(probe.blockerClosestY)
    local cz = tonumber(probe.blockerClosestZ)
    if (tonumber(probe.aheadWallDistance) or 0) > 0 then
        gLoaderState.renderProjectedLine(gLoaderState.screenPoint(mx, my, mz), gLoaderState.screenPoint(px, py, pz), 0, 210, 255, 255, COLLISION_LINE_SIZE)
        gLoaderState.renderWorldCross(px, py, pz, 0, 210, 255, 255, 24)
    end
    for i = 1, #walls do
        if walls[i] ~= nil then
            gLoaderState.renderSurfaceEdges(walls[i], 255, 0, 0, 255, COLLISION_LINE_SIZE + 1)
            gLoaderState.renderSurfaceNormal(walls[i], 255, 230, 0, 255)
        end
    end
    for i = 1, #aheadWalls do
        if aheadWalls[i] ~= nil then
            if #walls > 0 then
                gLoaderState.renderSurfaceEdges(aheadWalls[i], 255, 70, 0, 150, COLLISION_LINE_SIZE)
            end
            if cx ~= nil and cy ~= nil and cz ~= nil then
                gLoaderState.renderProjectedLine(gLoaderState.screenPoint(px, py, pz), gLoaderState.screenPoint(cx, cy, cz), 255, 170, 0, 255, COLLISION_LINE_SIZE + 1)
                gLoaderState.renderWorldCross(cx, cy, cz, 255, 70, 0, 255, 34)
            else
                gLoaderState.renderSurfaceCross(aheadWalls[i], 255, 70, 0, 255)
            end
        end
    end
    gLoaderState.renderSurfaceEdges(floor, 0, 255, 80, 220, COLLISION_LINE_SIZE)
end

function gLoaderState.renderCollisionDebug()
    if not gCollisionDebug or mb64_get_collision_probe == nil then return end
    local probe = mb64_get_collision_probe()
    if probe == nil then return end
    gLoaderState.renderCollisionGeometry(probe)
    if gCompactOverlay.enabled then return end
    local floor = probe.floor or {}
    local walls = probe.walls or {}
    local aheadWalls = probe.aheadWalls or {}
    local wall = walls[1] or aheadWalls[1] or {}
    local status = "CLEAR"
    if (tonumber(probe.wallCount) or 0) > 0 then
        status = "CONTACT WALL"
    elseif gLoaderState.collisionProbeBlocked(probe) then
        status = "PUSHED"
    elseif (tonumber(probe.aheadWallCount) or 0) > 0 then
        status = "LOOKAHEAD WALL"
    end
    local lines = {
        string.format("MB64 COLLISION %s", status),
        string.format("CYAN PROBE  ORANGE HIT  RED CONTACT"),
        string.format("POS %s %s %s GRID %d %d %d", gLoaderState.fmtNum(probe.x), gLoaderState.fmtNum(probe.y), gLoaderState.fmtNum(probe.z), tonumber(probe.gridX) or -1, tonumber(probe.gridY) or -1, tonumber(probe.gridZ) or -1),
        string.format("WALLS current=%d ahead=%d look=%s gap=%s", tonumber(probe.wallCount) or 0, tonumber(probe.aheadWallCount) or 0, gLoaderState.fmtNum(probe.aheadWallDistance), gLoaderState.fmtNum(probe.blockerGap)),
        string.format("BLOCKER type=%s obj=%s n=%.2f %.2f %.2f", tostring(wall.type or "none"), wall.object and "Y" or "N", tonumber(wall.nx) or 0, tonumber(wall.ny) or 0, tonumber(wall.nz) or 0),
        string.format("PUSH cur %.1f %.1f ahead %.1f %.1f", tonumber(probe.wallPushX) or 0, tonumber(probe.wallPushZ) or 0, tonumber(probe.aheadWallPushX) or 0, tonumber(probe.aheadWallPushZ) or 0),
    }
    gLoaderState.renderTextPanel(lines, COLLISION_HUD_X, COLLISION_HUD_Y, COLLISION_HUD_SCALE, COLLISION_HUD_LINE_H)
end

function gLoaderState.renderObjectDebug()
    if not gObjectDebug or mb64_get_object_debug_labels == nil then return end
    local labels = mb64_get_object_debug_labels()
    if labels == nil then return end
    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_NORMAL)
    for i = 1, #labels do
        local label = labels[i]
        local sx = tonumber(label.x)
        local sy = tonumber(label.y)
        local sz = tonumber(label.z)
        local text = hud_text(label.text or "")
        if sx ~= nil and sy ~= nil and sz ~= nil and text ~= "" then
            local p = gLoaderState.screenPoint(sx, sy, sz)
            if p ~= nil then
                local scale = 0.28
                local width = djui_hud_measure_text(text) * scale + 6
                djui_hud_set_color(255, 255, 255, 220)
                djui_hud_render_rect(p.x - 2, p.y - 3, width, 10)
                djui_hud_set_color(0, 0, 0, 255)
                djui_hud_print_text(text, p.x + 1, p.y, scale)
            end
        end
    end
end

function gLoaderState.renderNetworkLoading()
    if not gNetworkLoadingActive then return end

    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_NORMAL)
    djui_hud_set_color(255, 255, 255, 245)
    djui_hud_render_rect(42, 58, 236, 84)
    djui_hud_set_color(0, 0, 0, 255)
    djui_hud_print_text("MB64 NETWORK LOADING", 58, 74, 0.44)
    djui_hud_print_text(hud_text(mb64_level_stem(gNetworkLoadingName)), 58, 94, 0.34)

    local progress = "SYNCING LEVEL"
    if gPendingHostTransfer ~= nil then
        progress = string.format("DOWNLOADING %.0f/%.0f",
            tonumber(gPendingHostTransfer.nextOffset) or 0,
            tonumber(gPendingHostTransfer.size) or 0)
    end
    djui_hud_print_text(progress, 58, 110, 0.32)
    djui_hud_print_text(hud_text(gLoadStatus), 58, 126, 0.26)
end

function gCompactOverlay.clip(value, maxLen)
    local text = hud_text(tostring(value or ""))
    if #text <= maxLen then return text end
    return string.sub(text, 1, maxLen - 1) .. "+"
end

function gCompactOverlay.num(value)
    return tostring(math.floor((tonumber(value) or 0) + 0.5))
end

function gCompactOverlay.vec3(vec)
    if vec == nil then return "0 0 0" end
    return gCompactOverlay.num(vec.x) .. " " .. gCompactOverlay.num(vec.y) .. " " .. gCompactOverlay.num(vec.z)
end

function gCompactOverlay.angleY(angle)
    if angle == nil then return "0" end
    return gCompactOverlay.num(angle.y)
end

function gCompactOverlay.collisionSection()
    if not gCompactOverlay.metrics.coll or mb64_get_collision_probe == nil then return nil end
    local probe = mb64_get_collision_probe()
    if probe == nil then return nil end
    local walls = probe.walls or {}
    local aheadWalls = probe.aheadWalls or {}
    local wall = walls[1] or aheadWalls[1] or {}
    local status = "CLEAR"
    if (tonumber(probe.wallCount) or 0) > 0 then
        status = "CONTACT WALL"
    elseif gLoaderState.collisionProbeBlocked(probe) then
        status = "PUSHED"
    elseif (tonumber(probe.aheadWallCount) or 0) > 0 then
        status = "LOOKAHEAD WALL"
    end
    return {
        id = "collision",
        color = { 255, 112, 112 },
        rows = {
            { "COLL", status },
            { "GRID", string.format("%d %d %d", tonumber(probe.gridX) or -1, tonumber(probe.gridY) or -1, tonumber(probe.gridZ) or -1) },
            { "WALL", string.format("%d NOW %d AHEAD", tonumber(probe.wallCount) or 0, tonumber(probe.aheadWallCount) or 0) },
            { "LOOK", string.format("%s GAP %s", gLoaderState.fmtNum(probe.aheadWallDistance), gLoaderState.fmtNum(probe.blockerGap)) },
            { "PUSH", string.format("%.1f %.1f / %.1f %.1f", tonumber(probe.wallPushX) or 0, tonumber(probe.wallPushZ) or 0, tonumber(probe.aheadWallPushX) or 0, tonumber(probe.aheadWallPushZ) or 0) },
            { "BLKR", gCompactOverlay.clip(string.format("%s %s %.2f %.2f %.2f", tostring(wall.type or "none"), wall.object and "OBJ" or "TERR", tonumber(wall.nx) or 0, tonumber(wall.ny) or 0, tonumber(wall.nz) or 0), 30) },
        },
    }
end

function gCompactOverlay.performanceSection()
    if not gCompactOverlay.metrics.perf or mb64_get_performance_metrics == nil then return nil end
    local perf = mb64_get_performance_metrics()
    if perf == nil then return nil end
    return {
        id = "performance",
        color = { 196, 139, 255 },
        rows = {
            { "FPS", string.format("%d F %d", tonumber(perf.fps) or 0, tonumber(perf.frames) or 0) },
            { "LOAD", string.format("%d REND %d", tonumber(perf.loadMs) or 0, tonumber(perf.renderMs) or 0) },
            { "COLL", string.format("%d OBJ %d", tonumber(perf.collisionMs) or 0, tonumber(perf.objectsMs) or 0) },
            { "AREA", string.format("%d %d/%d", tonumber(perf.activeAreaMs) or 0, tonumber(perf.areaAvgUs) or 0, tonumber(perf.areaMaxUs) or 0) },
            { "VIS", string.format("%d/%d", tonumber(perf.visualsAvgUs) or 0, tonumber(perf.visualsMaxUs) or 0) },
            { "E2E", string.format("%d/%d", tonumber(perf.e2eAvgUs) or 0, tonumber(perf.e2eMaxUs) or 0) },
            { "PREP", string.format("%d/%d N%d", tonumber(perf.prepareAvgUs) or 0, tonumber(perf.prepareMaxUs) or 0, tonumber(perf.prepareSamples) or 0) },
        },
    }
end

function gCompactOverlay.sections()
    local m = gMarioStates[0]
    local sections = {}
    if gCompactOverlay.metrics.pos then
        table.insert(sections, {
            id = "level",
            color = { 93, 204, 181 },
            rows = {
                { "LEVEL", gCompactOverlay.clip(mb64_level_stem(gCurrentPath), 20) },
                { "STAT", gCompactOverlay.clip(gLoadStatus, 20) },
                { "FOCUS", gCompactOverlay.clip(gE2eFocusTarget or "-", 20) },
            },
        })
        table.insert(sections, {
            id = "mario",
            color = { 244, 197, 66 },
            rows = {
                { "MXYZ", m ~= nil and gCompactOverlay.vec3(m.pos) or "0 0 0" },
                { "MYAW", m ~= nil and gCompactOverlay.angleY(m.faceAngle) or "0" },
                { "ACT", m ~= nil and gCompactOverlay.num(m.action) or "0" },
            },
        })
        table.insert(sections, {
            id = "camera",
            color = { 111, 177, 255 },
            rows = {
                { "CXYZ", gCompactOverlay.vec3(gLakituState.pos) },
                { "CFCS", gCompactOverlay.vec3(gLakituState.focus) },
                { "CYAW", gCompactOverlay.num(gLakituState.yaw) },
            },
        })
    end
    local collision = gCompactOverlay.collisionSection()
    if collision ~= nil then
        table.insert(sections, collision)
    end
    local performance = gCompactOverlay.performanceSection()
    if performance ~= nil then
        table.insert(sections, performance)
    end
    return sections
end

function gCompactOverlay.render()
    if not gCompactOverlay.enabled then return end

    local sections = gCompactOverlay.sections()
    local totalRows = 0
    local labelWidth = 0
    local valueWidth = 0

    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_MONO)
    for i = 1, #sections do
        totalRows = totalRows + #sections[i].rows
        for j = 1, #sections[i].rows do
            local row = sections[i].rows[j]
            labelWidth = math.max(labelWidth, djui_hud_measure_text(row[1]) * gCompactOverlay.scale)
            valueWidth = math.max(valueWidth, djui_hud_measure_text(row[2]) * gCompactOverlay.scale)
        end
    end
    local contentWidth = gCompactOverlay.sectionBarW
        + gCompactOverlay.sectionGap
        + labelWidth
        + gCompactOverlay.columnGap
        + valueWidth
    local measuredWidth = math.ceil(gCompactOverlay.padX * 2 + contentWidth)
    gCompactOverlay.measuredWidth = math.max(gCompactOverlay.measuredWidth, measuredWidth)
    local height = totalRows * gCompactOverlay.lineH + gCompactOverlay.padY * 2
    local yStart = djui_hud_get_screen_height() - gCompactOverlay.bottomMargin - height

    djui_hud_set_color(8, 10, 12, 205)
    djui_hud_render_rect(gCompactOverlay.x, yStart, gCompactOverlay.measuredWidth, height)

    local y = yStart + gCompactOverlay.padY
    local textX = gCompactOverlay.x
        + gCompactOverlay.padX
        + gCompactOverlay.sectionBarW
        + gCompactOverlay.sectionGap
    for i = 1, #sections do
        local section = sections[i]
        local sectionHeight = #section.rows * gCompactOverlay.lineH
        djui_hud_set_color(section.color[1], section.color[2], section.color[3], 255)
        djui_hud_render_rect(
            gCompactOverlay.x + gCompactOverlay.padX,
            y,
            gCompactOverlay.sectionBarW,
            sectionHeight
        )
        for j = 1, #sections[i].rows do
            local row = sections[i].rows[j]
            djui_hud_set_color(195, 203, 215, 255)
            djui_hud_print_text(row[1], textX, y, gCompactOverlay.scale)
            djui_hud_set_color(255, 255, 255, 255)
            djui_hud_print_text(row[2], textX + labelWidth + gCompactOverlay.columnGap, y, gCompactOverlay.scale)
            y = y + gCompactOverlay.lineH
        end
    end
end

function gLoaderState.onHudRender()
    if not gShowDebugHud then
        gCompactOverlay.render()
        gLoaderState.renderNetworkLoading()
        gLoaderState.renderCollisionDebug()
        gLoaderState.renderObjectDebug()
        return
    end

    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(gCompactOverlay.enabled and FONT_MONO or FONT_NORMAL)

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

    gCompactOverlay.render()
    gLoaderState.renderNetworkLoading()
    gLoaderState.renderCollisionDebug()
    gLoaderState.renderObjectDebug()
end
hook_event(HOOK_ON_HUD_RENDER, gLoaderState.onHudRender)
