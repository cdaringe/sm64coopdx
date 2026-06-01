-- name: Bullet Bill Proof
-- description: E2E-only Bullet Bill framing helper.

gServerSettings.skipIntro = 1

local MODE = "wf-stock"
if type(mb64_get_env) == "function" then
    MODE = mb64_get_env("BULLET_BILL_PROOF_MODE") or MODE
end

local warped = false
local frame = 0
local spawned = nil
local lastState = ""

local function write_state(text)
    if text == lastState then return end
    lastState = text
    if type(log_to_console) == "function" then
        log_to_console("[BULLET_PROOF] " .. text, CONSOLE_MESSAGE_INFO)
    end
end

local function set_vec3f(v, x, y, z)
    v.x = x
    v.y = y
    v.z = z
end

local function find_bullet()
    local obj = obj_get_first_with_behavior_id(id_bhvBulletBill)
    local best = nil
    local bestDist = 1000000000
    while obj ~= nil do
        local dx = obj.oPosX - 1280
        local dy = obj.oPosY - 3712
        local dz = obj.oPosZ - 968
        local dist = dx * dx + dy * dy + dz * dz
        if dist < bestDist then
            best = obj
            bestDist = dist
        end
        obj = obj_get_next_with_same_behavior_id(obj)
    end
    return best
end

local function selected_model()
    if MODE == "manual-mb64-model" then
        return E_MODEL_MB64_BULLET_BILL or 74
    end
    return E_MODEL_BULLET_BILL
end

local function spawn_manual_bullet()
    if spawned ~= nil then return spawned end
    spawned = spawn_non_sync_object(id_bhvBulletBill, selected_model(), 1280, 3712, 968, function(o)
        o.oMoveAngleYaw = 0x8000
        o.oFaceAngleYaw = 0x8000
        o.oHomeX = 1280
        o.oHomeY = 3712
        o.oHomeZ = 968
    end)
    return spawned
end

local function frame_bullet(bullet)
    if bullet == nil then return end
    set_vec3f(gLakituState.focus, bullet.oPosX, bullet.oPosY + 30, bullet.oPosZ)
    set_vec3f(gLakituState.pos, bullet.oPosX, bullet.oPosY + 95, bullet.oPosZ - 780)
    camera_freeze()
    skip_camera_interpolation()
    set_override_fov(35)
end

local function place_mario()
    local m = gMarioStates[0]
    if m == nil then return end
    m.pos.x = 1280
    m.pos.y = 3712
    m.pos.z = -180
    m.vel.x = 0
    m.vel.y = 0
    m.vel.z = 0
    m.faceAngle.y = 0
    m.health = 0x880
end

local function update()
    frame = frame + 1
    if not warped then
        warped = true
        warp_to_level(LEVEL_WF, 1, 2)
        return
    end

    if gNetworkPlayers[0].currLevelNum ~= LEVEL_WF then return end

    place_mario()

    local bullet = nil
    if MODE == "manual-stock" or MODE == "manual-mb64-model" then
        bullet = spawn_manual_bullet()
    else
        bullet = find_bullet()
    end

    frame_bullet(bullet)

    local status = "mode=" .. MODE .. " frame=" .. tostring(frame)
    if bullet ~= nil then
        status = status
            .. " bullet model=" .. tostring(obj_get_model_id_extended(bullet))
            .. " pos=(" .. string.format("%.1f,%.1f,%.1f", bullet.oPosX, bullet.oPosY, bullet.oPosZ) .. ")"
            .. " action=" .. tostring(bullet.oAction)
            .. " timer=" .. tostring(bullet.oTimer)
            .. " yaw=" .. tostring(bullet.oMoveAngleYaw)
    else
        status = status .. " bullet=nil"
    end
    write_state(status)
end

local function hud()
    djui_hud_set_resolution(RESOLUTION_N64)
    djui_hud_set_color(255, 255, 255, 255)
    djui_hud_print_text("Bullet Bill Proof: " .. MODE, 8, 8, 0.5)
    if lastState ~= "" then
        djui_hud_print_text(lastState, 8, 18, 0.35)
    end
end

hook_event(HOOK_UPDATE, update)
hook_event(HOOK_ON_HUD_RENDER, hud)
