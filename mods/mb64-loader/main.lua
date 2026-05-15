-- name: MB64 Level Loader
-- description: Load a Mario Builder 64 (.mb64) level file into sm64coopdx.\nSet the level path in the mod menu below, then press Load.\nFor automated runs, set MB64_LEVEL or MB64_LEVEL_PATH before enabling this mod.\nThe loaded level data is available to other mods via mb64_get_loaded_info().

local MB64_DEFAULT_PATH = "assets/Gargamel's Getaway.mb64"
local gEnvLevelPath = mb64_get_env("MB64_LEVEL_PATH") or mb64_get_env("MB64_LEVEL")
local gShouldAutoLoad = gEnvLevelPath ~= nil

local gCurrentPath = gEnvLevelPath or MB64_DEFAULT_PATH
local gLoadStatus  = "not loaded"
local gLevelInfo   = nil

-- Load the level at gCurrentPath, updating gLoadStatus and gLevelInfo.
local function do_load()
    local ok = mb64_load_file(gCurrentPath)
    if ok then
        gLevelInfo   = mb64_get_loaded_info()
        gLoadStatus  = "loaded"
        log_to_console("[MB64] Loaded: " .. gCurrentPath, CONSOLE_MESSAGE_INFO)
    else
        gLevelInfo  = nil
        gLoadStatus = "FAILED"
        log_to_console("[MB64] FAILED to load: " .. gCurrentPath, CONSOLE_MESSAGE_ERROR)
    end
end

-- Mod-menu: input box to set the file path.
hook_mod_menu_inputbox("Level path", MB64_DEFAULT_PATH, 256, function(newPath)
    gCurrentPath = newPath
end)

-- Mod-menu: button to trigger the load.
hook_mod_menu_button("Load", function()
    do_load()
end)

-- On mods loaded, auto-load only when the caller explicitly supplied a level.
local function on_mods_loaded()
    if gShouldAutoLoad then
        do_load()
    end
end
hook_event(HOOK_ON_MODS_LOADED, on_mods_loaded)

-- HUD: overlay load status + summary in top-left corner.
local function on_hud_render()
    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_font(FONT_NORMAL)

    local color = (gLoadStatus == "loaded") and {r=0, g=255, b=0, a=200}
                                              or {r=255, g=80, b=80, a=200}
    djui_hud_set_color(color.r, color.g, color.b, color.a)
    djui_hud_print_text("[MB64] " .. gLoadStatus, 4, 4, 0.5)

    if gLevelInfo ~= nil then
        djui_hud_set_color(220, 220, 220, 180)
        local summary = string.format("tiles=%d objs=%d theme=%d author=%s",
            gLevelInfo.tile_count,
            gLevelInfo.object_count,
            gLevelInfo.theme,
            gLevelInfo.author)
        djui_hud_print_text(summary, 4, 14, 0.4)
    end
end
hook_event(HOOK_ON_HUD_RENDER, on_hud_render)
