
ConceptLoop = ConceptLoop or {}
ConceptLoop.END_SET_GLB       = "models/end_set_v012.glb"
ConceptLoop.END_SET_KEYFRAMES = "end_set_keyframes.json"
ConceptLoop.FIG1C_WORLD_POSES = "fig1c_world_poses.json"
ConceptLoop.FIG1C_DOOR_PATH   = "shot1c_door.json"
ConceptLoop.FIG1C_CHILD_PROP  = "props/fig1c_m01/fig1c_child/prop.json"
ConceptLoop.FIG1C_ADULT_PROP  = "props/fig1c_m01/fig1c_adult/prop.json"
ConceptLoop.FIG1C_ORIGIN      = { 2.19, 0.0, 6.12 }
ConceptLoop.FIG1C_YAW_DEG     = -78.0
ConceptLoop.EndHooks = ConceptLoop.EndHooks or {
    on_chase_caught   = function()
        Fox.Log("END_EVENT:on_chase_caught")
        if StageScene.TriggerLisaJumpscare() then
            ConceptLoop.end_lisa_caught = true
            StageScene.SetBloom(0.25, 2.60, 1.50)
        end
    end,
    on_lamp_off       = function() Fox.Log("END_EVENT:on_lamp_off") end,
    on_flying_door    = function() Fox.Log("END_EVENT:on_flying_door") end,
    on_wall_door_open = function() Fox.Log("END_EVENT:on_wall_door_open") end,
    on_end_title      = function()
        Fox.Log("END_EVENT:on_end_title")
        if ConceptLoop.audio_handles then
            for _, k in ipairs({"end_fans", "fan_rattle", "stairs_amb", "amb", "pursuit"}) do
                if ConceptLoop.audio_handles[k] and ConceptLoop.audio_handles[k] ~= 0 then
                    StageScene.StopAudio(ConceptLoop.audio_handles[k], 0.65)
                    ConceptLoop.audio_handles[k] = nil
                end
            end
        end
        StageScene.PlayAudio("title_sting", nil, 0.92, false, "")
    end,
}
function on_chase_caught()
    if ConceptLoop.EndHooks and type(ConceptLoop.EndHooks.on_chase_caught) == "function" then
        ConceptLoop.EndHooks.on_chase_caught()
    else
        Fox.Log("END_EVENT:on_chase_caught")
    end
end
function on_end_title()
    if ConceptLoop.EndHooks and type(ConceptLoop.EndHooks.on_end_title) == "function" then
        ConceptLoop.EndHooks.on_end_title()
    else
        Fox.Log("END_EVENT:on_end_title")
    end
end
local function emit_end_hook(name, ...)
    local fn = ConceptLoop.EndHooks and ConceptLoop.EndHooks[name]
    if type(fn) == "function" then
        fn(...)
    else
        Fox.Log("END_EVENT:" .. name)
    end
end
ConceptLoop.SoundHooks = ConceptLoop.SoundHooks or {
    on_ball_enters_room    = function()
        StageScene.PlayAudio("ball_roll", {1.52, 0.11, 6.16}, 0.67, false, "")
    end,
    on_light_flash         = function(fi, lumen) end,
    on_head_appears        = function()
        StageScene.PlayAudio("bulb_flash_sting", {1.32, 1.77, 6.28}, 0.46, false, "world")
        StageScene.PlayAudio("gap_intake", {1.72, 0.30, 6.2}, 0.80, false, "")
    end,
    on_hands_grab_head     = function()
        ConceptLoop.audio_handles.cry = StageScene.PlayAudio("door_cry", {1.54, 0.34, 6.20}, 0.93, false, "")
    end,
    on_worms_come_out      = function()
        StageScene.PlayAudio("skitter_close", {1.92, 0.3, 6.2}, 0.54, false, "")
    end,
    on_face_at_knob_height = function() end,
    on_door_slam           = function()
        local a = ConceptLoop.audio_handles
        if a.cry then
            StageScene.StopAudio(a.cry, 0.012)
            a.cry = nil
        end
        StageScene.PlayAudio("door_slam", {1.11, 0.9, 6.31}, 1.0, false, "")
        StageScene.PlayAudio("latch_pressure", nil, 0.79, false, "")
        a.chorus = StageScene.PlayAudio("wall_chorus", nil, 0.21, true, "")
    end,
}
local function emit_p1c_hook(name, ...)
    Fox.Log("P1C_EVENT:" .. name)
    local fn = ConceptLoop.SoundHooks and ConceptLoop.SoundHooks[name]
    if type(fn) == "function" then
        fn(...)
    end
end
local JUMPSCARE_LIGHT_CURVE = {
    {0.00, 1.00}, {0.04, 0.15}, {0.12, 0.88}, {0.16, 0.10}, {0.24, 0.38},
    {0.48, 0.14}, {0.74, 0.00}, {0.82, 0.00},
    {0.83, 0.92}, {0.92, 0.78}, {0.98, 0.08}, {1.25, 0.06}, {1.49, 0.06},
    {1.50, 0.82}, {1.62, 0.60}, {2.00, 0.50}, {2.45, 0.56}, {2.69, 0.54},
    {2.70, 1.00}, {2.86, 0.94}, {2.90, 0.12}, {3.02, 0.12},
    {3.03, 0.78}, {3.20, 0.72}, {3.26, 0.16}, {3.42, 0.72}, {3.58, 0.18},
    {3.86, 0.92}, {4.00, 0.14}, {4.32, 0.70}, {4.46, 0.12}, {4.54, 0.68},
    {4.80, 0.12}, {5.04, 0.65}, {5.16, 0.05}, {5.26, 0.00},
    {5.30, 0.35}, {5.38, 0.00},
}
local CORRIDOR_FLICKER_CURVE = {
    {0.00, 0.12}, {1.40, 0.12}, {1.48, 0.78}, {1.62, 0.90}, {2.50, 0.85},
    {2.58, 0.20}, {2.76, 0.88}, {3.85, 0.80}, {3.95, 0.12}, {5.40, 0.12},
    {5.48, 1.00}, {5.80, 0.90}, {6.30, 0.42}, {6.65, 0.12}, {8.00, 0.12},
}
local function clamp(x, lo, hi)
    if x < lo then return lo end
    if x > hi then return hi end
    return x
end
local function lerp(a, b, t)
    return a + (b - a) * t
end
local function smoothstep(t)
    t = clamp(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)
end
local function sample_curve(curve, t)
    if t <= curve[1][1] then return curve[1][2] end
    for i = 1, #curve - 1 do
        local a, b = curve[i], curve[i + 1]
        if t <= b[1] then
            local span = b[1] - a[1]
            if span <= 1e-5 then return b[2] end
            return lerp(a[2], b[2], (t - a[1]) / span)
        end
    end
    return curve[#curve][2]
end
local function marker(name, fallback)
    local x, y, z = StageScene.GetMarker(name)
    if x ~= nil then
        return { x, y, z }
    end
    return fallback
end
local FOG_SEG1   = { dens = 0.0115, r = 0.96, g = 1.44, b = 1.88, near = 2.4, far = 17.5, lr = 0.0048, lg = 0.0078, lb = 0.0110 }
local FOG_1E     = { dens = 0.0125, r = 0.44, g = 0.50, b = 0.60, near = 2.2, far = 17.0, lr = 0.0078, lg = 0.0098, lb = 0.0125 }
local FOG_SEG2   = { dens = 0.036, r = 0.34, g = 0.30, b = 0.62, near = 2.2, far = 12.0, lr = 0.0005, lg = 0.0004, lb = 0.0012 }
local FOG_SEG3   = { dens = 0.042, r = 0.95, g = 1.20, b = 1.42, near = 1.6, far = 16.0, lr = 0.0008, lg = 0.0010, lb = 0.0014 }
local FOG_STAIRS = { dens = 0.045, r = 0.85, g = 0.84, b = 0.82, near = 1.0, far = 12.0, lr = 0.0006, lg = 0.0006, lb = 0.0006 }
local FOG_END_CORRIDOR = { dens = 0.022, r = 0.52, g = 0.92, b = 1.65, near = 2.4, far = 19.0, lr = 0.0050, lg = 0.0080, lb = 0.0140 }
local FOG_END_STAIRS   = { dens = 0.032, r = 0.72, g = 0.64, b = 0.50, near = 1.2, far = 13.5, lr = 0.0060, lg = 0.0055, lb = 0.0050 }
local function copy_fog(src)
    return {
        dens = src.dens, r = src.r, g = src.g, b = src.b,
        near = src.near, far = src.far,
        lr = src.lr, lg = src.lg, lb = src.lb,
    }
end
local function apply_fog(f)
    StageScene.SetAtmosphere(f.dens, f.r, f.g, f.b, f.near, f.far, f.lr, f.lg, f.lb)
end
local LOOK_SEG1 = {
    ca = 1.50, vig = 0.24, soft = 0.37,
    sat = 0.96, con = 0.94, roll = 0.32, gamma = 0.95,
    sr = 0.88, sg = 0.98, sb = 1.05, hr = 0.98, hg = 1.00, hb = 1.02,
    lr = 0.040, lg = 0.062, lb = 0.080,
    h_sc = 0.018, h_an = 0.64, h_hf = 0.34, h_md = 15.0, h_by = 0.0,
    hr_c = 0.82, hg_c = 0.94, hb_c = 1.04,
    dof_f = 3.6, dof_ap = 4.40, dof_fl = 40.0, mb = 1.0 / 28.0, gi = 0.40,
}
local LOOK_1E = {
    ca = 0.84, vig = 0.20, soft = 0.44,
    sat = 0.90, con = 1.02, roll = 0.34, gamma = 0.94,
    sr = 0.94, sg = 0.97, sb = 1.01, hr = 1.03, hg = 1.00, hb = 0.95,
    lr = 0.016, lg = 0.017, lb = 0.019,
    h_sc = 0.014, h_an = 0.54, h_hf = 0.42, h_md = 14.5, h_by = 0.0,
    hr_c = 0.78, hg_c = 0.82, hb_c = 0.88,
    dof_f = 6.8, dof_ap = 2.80, dof_fl = 40.0, mb = 1.0 / 30.0, gi = 1.85,
}
local LOOK_SEG2 = {
    ca = 0.90, vig = 0.22, soft = 0.52,
    sat = 0.92, con = 1.00, roll = 0.34, gamma = 0.93,
    sr = 0.90, sg = 0.94, sb = 1.06, hr = 1.04, hg = 0.99, hb = 0.94,
    lr = 0.008, lg = 0.009, lb = 0.012,
    h_sc = 0.028, h_an = 0.58, h_hf = 0.68, h_md = 12.0, h_by = 0.0,
    hr_c = 0.80, hg_c = 0.76, hb_c = 1.08,
    dof_f = 0.0, dof_ap = 2.6, dof_fl = 36.0, mb = 1.0 / 42.0, gi = 1.70,
}
local LOOK_HSH_LOOM = {
    ca = 0.95, vig = 0.26, soft = 0.54,
    sat = 0.94, con = 1.00, roll = 0.36, gamma = 0.90,
    sr = 0.86, sg = 0.96, sb = 1.04, hr = 1.00, hg = 0.97, hb = 0.92,
    lr = 0.018, lg = 0.026, lb = 0.028,
    h_sc = 0.022, h_an = 0.56, h_hf = 0.45, h_md = 12.0, h_by = 0.0,
    hr_c = 0.92, hg_c = 0.94, hb_c = 0.90,
    dof_f = 0.0, dof_ap = 2.8, dof_fl = 34.0, mb = 1.0 / 38.0, gi = 1.65,
}
local LOOK_HSH_REACH = {
    ca = 1.00, vig = 0.24, soft = 0.36,
    sat = 0.86, con = 0.96, roll = 0.36, gamma = 0.92,
    sr = 0.86, sg = 0.98, sb = 1.04, hr = 1.02, hg = 1.00, hb = 0.94,
    lr = 0.026, lg = 0.038, lb = 0.044,
    h_sc = 0.028, h_an = 0.58, h_hf = 0.32, h_md = 12.0, h_by = 0.0,
    hr_c = 0.90, hg_c = 0.96, hb_c = 0.96,
    dof_f = 0.0, dof_ap = 2.4, dof_fl = 32.0, mb = 1.0 / 34.0, gi = 1.70,
}
local LOOK_HSH_CHASE = {
    ca = 1.00, vig = 0.26, soft = 0.52,
    sat = 0.92, con = 1.02, roll = 0.34, gamma = 0.96,
    sr = 0.84, sg = 0.94, sb = 1.06, hr = 1.02, hg = 1.00, hb = 0.94,
    lr = 0.024, lg = 0.030, lb = 0.038,
    h_sc = 0.110, h_an = 0.66, h_hf = 0.24, h_md = 11.5, h_by = 0.0,
    hr_c = 0.68, hg_c = 0.78, hb_c = 0.88,
    dof_f = 0.0, dof_ap = 2.8, dof_fl = 30.0, mb = 1.0 / 28.0, gi = 1.45,
}
local LOOK_END_CORRIDOR = {
    ca = 0.95, vig = 0.28, soft = 0.48,
    sat = 0.88, con = 0.98, roll = 0.36, gamma = 0.96,
    sr = 0.80, sg = 0.94, sb = 1.08, hr = 1.00, hg = 0.99, hb = 0.98,
    lr = 0.020, lg = 0.030, lb = 0.046,
    h_sc = 0.042, h_an = 0.64, h_hf = 0.28, h_md = 15.0, h_by = 0.0,
    hr_c = 0.32, hg_c = 0.66, hb_c = 1.00,
    dof_f = 0.0, dof_ap = 2.8, dof_fl = 28.0, mb = 1.0 / 26.0, gi = 1.55,
}
local LOOK_END_STAIRS = {
    ca = 0.85, vig = 0.26, soft = 0.40,
    sat = 0.84, con = 0.95, roll = 0.36, gamma = 0.88,
    sr = 0.92, sg = 0.94, sb = 0.98, hr = 1.08, hg = 0.95, hb = 0.78,
    lr = 0.006, lg = 0.007, lb = 0.008,
    h_sc = 0.040, h_an = 0.52, h_hf = 0.22, h_md = 10.0, h_by = -2.6,
    hr_c = 1.06, hg_c = 0.94, hb_c = 0.76,
    dof_f = 1.85, dof_ap = 2.2, dof_fl = 28.0, mb = 1.0 / 34.0, gi = 1.45,
}
local function copy_look(src)
    local dst = {}
    for k, v in pairs(src) do dst[k] = v end
    return dst
end
local function apply_look(L, skip_dof)
    StageScene.SetLens(L.ca, L.vig, L.soft)
    StageScene.SetFilmicGrade(L.sat, L.con, L.roll, L.gamma, L.sr, L.sg, L.sb, L.hr, L.hg, L.hb, L.lr, L.lg, L.lb)
    StageScene.SetHaze(L.h_sc, L.h_an, L.h_hf, L.h_md, L.h_by, L.hr_c, L.hg_c, L.hb_c)
    if not skip_dof then
        StageScene.SetDof(true, L.dof_f, L.dof_ap, L.dof_fl, false)
    end
    StageScene.SetMotionBlur(L.mb)
    StageScene.SetGiBoost(L.gi)
end
local function blend_look(cur, dst, k)
    for key, val in pairs(dst) do
        cur[key] = lerp(cur[key] or val, val, k)
    end
    apply_look(cur, false)
end
local OPEN_SET_LIGHT_NAMES = {
    "Light_Window1_DaylightKey",
    "Light_Window1_SkyBounce",
    "Light_Window1_FloorBounce",
    "Light_Corridor_MidFill",
    "Light_Corridor_FarGloom",
    "Light_Door2_InteriorWarm",
}
local SHOT1G_FLOOR_Y_LOCAL = 0.343718
local SHOT1G_CHILD_SCALE = 1.39
local SHOT1G_ORIGIN = { -4.07, -SHOT1G_FLOOR_Y_LOCAL * SHOT1G_CHILD_SCALE, 16.485 }
local SHOT1G_YAW = -90.0
local SHOT1G_FPS = 29.97
local SHOT1G_SLUG_LIFT = -0.077 * SHOT1G_CHILD_SCALE
local SHOT1G_POST_DIM = 1.55
local TOY_ROBOT_UPRIGHT = { pos = { -1.4462, 0.0,   16.2681 }, rot = {   0.0,     72.0,     0.0   } }
local TOY_ROBOT_KNOCKED = { pos = { -1.2600, 0.045, 16.0800 }, rot = { -75.151, -147.082, -70.732 } }
local TOY_UFO_1F_POS    = { -2.3144, 0.0, 16.9216 }
local TOY_UFO_1G_POS    = { -4.6414, 0.0, 15.6459 }
local HSH_FPS = 29.97003
local HSH_SKIN_GAIN = 1.50
local HSH_STRIDE_M = 1.500
local HSH_LOOP_FRAMES = 65.0
local HSH_PLAYER_RUN_MPS = 1.51 * 1.85
local HSH_CHASE_SPEED_MPS = HSH_PLAYER_RUN_MPS * 0.92
local HSH_GRAB_REACH_M = 1.82
local HSH_LOOM_ANCHOR       = { -7.5329, 0.0, 16.5357 }
local HSH_HAND_REACH_ANCHOR = { -3.5500, 0.0, 16.5357 }
local HSH_CHASE_ANCHOR      = {  0.0643, 0.0, 16.5357 }
local HSH_FAR_CRAWL_ANCHOR  = {  0.0000, 0.0, -2.5000 }
local HSH_MAIN_MANIFESTS = {
    hsh_loom        = "props/hsh/hsh_loom_v3.json",
    hsh_grab        = "props/hsh/hsh_grab_v5.json",
}
local HSH_END_MANIFESTS = {
    hsh_grab        = "props/hsh/hsh_grab_v5.json",
    hsh_far_crawl   = "props/hsh/hsh_far_crawl_v6.json",
}
local function hide_all_hsh()
    local names = { "hsh_loom", "hsh_hand_reach", "hsh_crawl_chase", "hsh_crawl_loop", "hsh_grab", "hsh_far_crawl", "hsh_bound", "hsh_brace", "hsh_dive" }
    for _, nm in ipairs(names) do
        StageScene.SetPropVisible(nm, false)
    end
end
local function ensure_hsh_loaded(is_end_set)
    if is_end_set then
        if ConceptLoop.hsh_end_loaded then return true end
        local all_ok = true
        for nm, path in pairs(HSH_END_MANIFESTS) do
            if StageScene.LoadProp(nm, path) then
                StageScene.SetPropTint(nm, HSH_SKIN_GAIN, HSH_SKIN_GAIN, HSH_SKIN_GAIN, 1.0)
                StageScene.SetPropVisible(nm, false)
            else
                all_ok = false
            end
        end
        ConceptLoop.bound_loaded = StageScene.LoadProp("hsh_bound", "props/hsh/hsh_bound_v2.json")
        StageScene.SetPropVisible("hsh_bound", false)
        ConceptLoop.brace_loaded = StageScene.LoadProp("hsh_brace", "props/hsh/hsh_brace_v2.json")
        StageScene.SetPropVisible("hsh_brace", false)
        ConceptLoop.hsh_end_loaded = all_ok
        if all_ok then Fox.Log("HSH_EVENT:end_props_loaded") end
        return all_ok
    else
        if ConceptLoop.hsh_main_loaded then return true end
        local all_ok = true
        for nm, path in pairs(HSH_MAIN_MANIFESTS) do
            if StageScene.LoadProp(nm, path) then
                StageScene.SetPropTint(nm, HSH_SKIN_GAIN, HSH_SKIN_GAIN, HSH_SKIN_GAIN, 1.0)
                StageScene.SetPropVisible(nm, false)
            else
                all_ok = false
            end
        end
        ConceptLoop.bound_loaded = StageScene.LoadProp("hsh_bound", "props/hsh/hsh_bound_v2.json")
        StageScene.SetPropVisible("hsh_bound", false)
        ConceptLoop.dive_loaded = StageScene.LoadProp("hsh_dive", "props/hsh/hsh_dive_v3.json")
        StageScene.SetPropVisible("hsh_dive", false)
        ConceptLoop.hsh_main_loaded = all_ok
        if all_ok then Fox.Log("HSH_EVENT:main_props_loaded") end
        return all_ok
    end
end
local function hsh_reach_gain(fi)
    return sample_curve({ {1919.0, 0.04}, {1922.0, 0.10}, {1925.0, 0.42}, {1929.0, 0.85}, {1932.0, 1.0}, {1937.0, 1.0}, {1939.0, 0.50}, {1941.0, 0.12}, {1945.0, 0.03} }, fi)
end
local function show_hsh_action(name, x, y, z, yaw_deg, frame, is_end_set)
    if not ensure_hsh_loaded(is_end_set) then return false end
    hide_all_hsh()
    StageScene.SetPropTint(name, HSH_SKIN_GAIN, HSH_SKIN_GAIN, HSH_SKIN_GAIN, 1.0)
    StageScene.SetPropTransform(name, x, y, z, 0.0, yaw_deg, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropAnimFrame(name, frame)
    StageScene.SetPropVisible(name, true)
    return true
end
local function show_hsh_end_chase(z, loop_fi)
    if not ensure_hsh_loaded(true) then return false end
    hide_all_hsh()
    local y_off = sample_curve({
        { 1.0,  0.26}, {16.0,  0.24}, {26.0,  0.14},
        {35.0, -0.02}, {46.0, -0.18}, {53.0, -0.32},
        {61.0,  0.12}, {66.0,  0.26},
    }, loop_fi)
    StageScene.SetPropTint("hsh_crawl_loop", HSH_SKIN_GAIN, HSH_SKIN_GAIN, HSH_SKIN_GAIN, 1.0)
    StageScene.SetPropTransform("hsh_crawl_loop", 0.0, y_off, z, 0.0, 180.0, 0.0, 0.74, 0.58, 0.74)
    StageScene.SetPropAnimFrame("hsh_crawl_loop", loop_fi)
    StageScene.SetPropVisible("hsh_crawl_loop", true)
    return true
end
local function show_hsh_loom(fi)
    if not ensure_hsh_loaded(false) then return false end
    hide_all_hsh()
    StageScene.SetPropTint("hsh_loom", 0.92, 0.70, 0.47, 1.0)
    StageScene.SetPropTransform("hsh_loom", HSH_LOOM_ANCHOR[1] + 2.98, 0.52, 16.62, 0.0, 90.0, 0.0, 0.80, 0.76, 0.80)
    StageScene.SetPropAnimFrame("hsh_loom", clamp(fi, 1874.0, 1886.0))
    StageScene.SetPropVisible("hsh_loom", true)
    return true
end
local function show_hsh_crawl_chase(fi)
    if not ensure_hsh_loaded(false) then return false end
    hide_all_hsh()
    local f = clamp(fi, 1952.0, 2022.0)
    local x_pos = sample_curve({
        {1952.0, -0.40}, {1960.0, -0.30}, {1975.0,  0.15},
        {1985.0,  0.46}, {1996.0,  0.52}, {2008.0,  0.58}, {2022.0, 0.72},
    }, f)
    local y_off = sample_curve({
        {1952.0,  0.18}, {1960.0,  0.22}, {1975.0,  0.34},
        {1985.0,  0.42}, {1996.0,  0.24}, {2008.0,  0.04}, {2022.0, 0.08},
    }, f)
    local z_pos = sample_curve({
        {1952.0, 16.30}, {1960.0, 16.28}, {1985.0, 16.18},
        {1996.0, 16.34}, {2008.0, 16.46}, {2022.0, 16.50},
    }, f)
    local sc_xz = sample_curve({
        {1952.0, 0.80}, {1960.0, 0.78}, {1985.0, 0.74}, {1996.0, 0.84}, {2008.0, 0.94}, {2022.0, 0.92},
    }, f)
    local sc_y = sample_curve({
        {1952.0, 0.80}, {1960.0, 0.78}, {1985.0, 0.74}, {1996.0, 0.84}, {2008.0, 0.92}, {2022.0, 0.90},
    }, f)
    StageScene.SetPropTint("hsh_crawl_chase", 2.15, 1.92, 1.70, 1.0)
    StageScene.SetPropTransform("hsh_crawl_chase", x_pos, y_off, z_pos, 0.0, 90.0, 0.0, sc_xz, sc_y, sc_xz)
    StageScene.SetPropAnimFrame("hsh_crawl_chase", f)
    StageScene.SetPropVisible("hsh_crawl_chase", true)
    local hsh_dim = sample_curve({
        {1948.0, 0.38}, {1950.0, 0.38}, {1960.0, 0.32}, {1970.0, 0.42}, {1978.0, 1.00}, {1985.0, 1.00},
    }, f)
    local sx = x_pos + 0.95
    local sy = y_off + 1.15
    local sz = z_pos + 0.15
    StageScene.SetLightPos("L_ambush_flash", sx, sy, sz)
    StageScene.SetLightAim("L_ambush_flash", (x_pos - 0.15) - sx, (y_off + 0.55) - sy, (z_pos - 0.10) - sz, 42.0, 20.0, 2.25)
    StageScene.SetLight("L_ambush_flash", true, 1850.0 * hsh_dim, 1.00, 0.90, 0.76)
    StageScene.SetLightPos("L_kneeling_rim", x_pos + 1.15, y_off + 0.80, z_pos + 0.20)
    StageScene.SetLightAim("L_kneeling_rim", -0.92, -0.35, -0.15, 38.0, 18.0, 2.10)
    StageScene.SetLight("L_kneeling_rim", true, 1050.0 * hsh_dim, 0.96, 0.86, 0.74)
    return true
end
local TOY_SET_LIGHT_SPECS = {
    { name = "Light_Toy_1F_FarLeft",         lm =  42.0, col = {0.46, 1.00, 0.56}, shots = {S03_1F=true, S04_1G=true, S06_1I=true} },
    { name = "Light_Toy_1F_Yellow",          lm =  78.0, col = {1.00, 0.72, 0.22}, shots = {S03_1F=true, S04_1G=true, S06_1I=true} },
    { name = "Light_Toy_1F_Cyan",            lm =  82.0, col = {0.24, 0.96, 0.86}, shots = {S03_1F=true, S04_1G=true, S06_1I=true} },
    { name = "Light_Toy_1F_Robot1_Cyan",     lm = 175.0, col = {0.20, 0.68, 1.00}, shots = {S03_1F=true, S04_1G=true} },
    { name = "Light_Toy_1F_Robot1_Magenta",  lm = 185.0, col = {0.96, 0.24, 1.00}, shots = {S03_1F=true, S04_1G=true} },
    { name = "Light_Toy_1F_Robot1_Knocked",  lm =  95.0, col = {0.64, 0.42, 0.94}, shots = {S06_1I=true} },
    { name = "Light_Toy_1F_UFO1",            lm =  88.0, col = {0.64, 1.00, 0.48}, shots = {S03_1F=true, S04_1G=true, S06_1I=true} },
    { name = "Light_Toy_1F_Pink",            lm =  78.0, col = {1.00, 0.24, 0.62}, shots = {S03_1F=true, S04_1G=true, S06_1I=true} },
    { name = "Light_Toy_1G_Blue",            lm =  98.0, col = {0.22, 0.56, 1.00}, shots = {S03_1F=true, S04_1G=true, S05_1H=true} },
    { name = "Light_Toy_1G_Orange",          lm = 128.0, col = {1.00, 0.36, 0.10}, shots = {S03_1F=true, S04_1G=true, S05_1H=true} },
    { name = "Light_Toy_1G_Robot2",          lm = 125.0, col = {0.58, 0.34, 1.00}, shots = {S03_1F=true, S04_1G=true, S05_1H=true} },
    { name = "Light_Toy_1G_Violet",          lm =  95.0, col = {0.66, 0.28, 1.00}, shots = {S03_1F=true, S04_1G=true, S05_1H=true} },
    { name = "Light_Toy_1G_UFO2",            lm = 148.0, col = {0.34, 1.00, 0.38}, shots = {S03_1F=true, S04_1G=true, S05_1H=true} },
    { name = "Light_Corridor_1F_CoolBounce",   lm = 320.0, col = {0.52, 0.66, 0.94}, shots = {S03_1F=true, S04_1G=true} },
    { name = "Light_Corridor_1E_CornerSpill",  lm = 620.0, col = {0.56, 0.70, 0.90}, shots = {S03_1F_ENTRY=true} },
    { name = "Light_Corridor_1G_LeftWallFill", lm = 360.0, col = {0.54, 0.68, 0.94}, shots = {S04_1G=true, S05_1H=true} },
    { name = "Light_Corridor_1G_FloorAmbient", lm =  60.0, col = {0.52, 0.60, 0.90}, shots = {S04_1G=true, S05_1H=true} },
    { name = "Light_1H_DoorwayFlash",          lm = 520.0, col = {0.78, 0.86, 0.90}, shots = {S05_1H_FLASH=true} },
    { name = "Light_1H_CeilingAmbient",        lm = 340.0, col = {0.74, 0.88, 0.88}, shots = {S05_1H_CEILING=true} },
    { name = "Light_1I_Doorway1E_Spill",       lm = 2400.0, col = {1.00, 0.95, 0.84}, shots = {S06_1I=true} },
    { name = "Light_1I_CorridorFill",          lm = 620.0, col = {0.68, 0.82, 0.92}, shots = {S06_1I=true} },
}
local Clockwork = {
    { "Toy_DomeDoll_1F_Cyan",     "1F_Cyan",        0.27,   16.38, 165,  1.42,   0.19, 1.05, 0.105,   9 },
    { "Toy_DomeDoll_1F_FarLeft",  "1F_FarLeft",     1.18,   16.29, 277,  1.08,   0.52, 1.04, 0.068,  -6 },
    { "Toy_DomeDoll_1F_Yellow",   "1F_Yellow",     1.045,   16.99, 207,  1.21,   0.24, 1.08, 0.154, -11 },
    { "Toy_RedClown_1F",          nil,            -0.992,   16.71, 207,  1.24,   0.13, 1.10, 0.086, -12 },
    { "Toy_Robot_1F",             "1F_Robot1",     -1.81,   16.65,  94, 1.396, -0.184, 1.29, 0.145, 6.7, tick=true },
    { "Toy_DomeDoll_1F_Pink",     "1F_Pink",       -2.37,   16.39, 183,  1.23,   0.88, 0.94, 0.053,   5 },
    { "Toy_Robot_1G",             "1G_Robot2",     -3.70,  17.315, 106,  1.18,   0.71, 1.04, 0.066, -12, tick=true },
    { "Toy_DomeDoll_1G_Blue",     "1G_Blue",       -3.27,   17.37, 150,  1.18,   0.07, 0.95, 0.077,   6 },
    { "Toy_DomeDoll_1G_Orange",   "1G_Orange",     -3.38,  16.955, 141,  1.37,   0.52, 0.91, 0.064, -10 },
    { "Toy_DomeDoll_1G_Violet",   "1G_Violet",     -3.30,   16.35, 158,  1.27,   0.33, 0.84, 0.071,   6 },
    { "Toy_RedDoll_1G",           nil,            -3.365,   15.92, 134,  1.21,   0.46, 0.94, 0.043,  10 },
}
function Clockwork.set_power(power, lamps)
    Clockwork.power = power
    Clockwork.lamps = lamps or power
    StageScene.SetToyPower(Clockwork.lamps)
end
function Clockwork.light(name, on, lumen, r, g, b)
    local power = Clockwork.power or 1
    StageScene.SetLight(name, on and power > 0, lumen * power, r, g, b)
end
Clockwork.MIST = {
    ["1F_Cyan"]    = { 1, 0.010, 0.030, 0.165, 0.29, 0.09, 0.10, 0.65 },
    ["1F_Yellow"]  = { 2, 0.175, 0.124, 0.032, 0.20, 0.07, 0.11, 0.85 },
    ["1F_FarLeft"] = { 3, 0.060, 0.058, 0.034, 0.20, -0.16, 0.07, 0.75 },
    ["1F_Robot1"]  = { 4, 0.060, 0.300, 0.480, 0.27, 0.15, 0.24, 0.60 },
    ["1F_Pink"]    = { 5, 0.170, 0.030, 0.150, 0.19, 0.05, 0.10, 0.65 },
    ["1G_Robot2"]  = { 6, 0.085, 0.040, 0.170, 0.24, 0.06, 0.20, 0.60 },
    ["1G_Blue"]    = { 7, 0.018, 0.092, 0.120, 0.27, 0.04, 0.12, 0.65 },
    ["1G_Orange"]  = { 8, 0.170, 0.036, 0.016, 0.21, 0.02, 0.09, 0.60 },
    ["1G_Violet"]  = { 9, 0.110, 0.026, 0.200, 0.25, 0.04, 0.10, 0.65 },
}
function Clockwork.mist(light, x, z, dx, dz, gain, size)
    local m = Clockwork.MIST[light]
    local k = (Clockwork.power or 1) * (gain or 1) * (Clockwork.air or 1)
    size = size or 1
    StageScene.SetPuff(m[1], x - dx * m[6], m[7] * size, z - dz * m[6], m[5] * size, m[2] * k, m[3] * k, m[4] * k, m[8])
end
Clockwork.MARCH = {
    Toy_DomeDoll_1F_Pink    = { 1598, 0.0097, 197 },
    Toy_DomeDoll_1F_Cyan    = { 1435, 0.0061, 186 },
    Toy_DomeDoll_1F_Yellow  = { 1416, 0.0118, 200 },
    Toy_DomeDoll_1F_FarLeft = { 1446, 0.0110, 238 },
    Toy_RedClown_1F         = { 1474, 0.0031, 236 },
    Toy_Robot_1F            = { 1500, 0.0052, nil, 213, 0.0031 },
}
Clockwork.PACE = { 6.5, 1150, 7.6, 1230, 8.6, 1300, 10.5, 1400, 12.2, 1450, 14.2, 1505, 15.4, 1548, 16.4, 1612 }
function Clockwork.march(dt, z)
    local at = ConceptLoop.toy_frame
    if not at then return end
    if ConceptLoop.beat_hold then
        ConceptLoop.toy_frame = ConceptLoop.beat_hold
        return
    end
    local rate = clamp(0.45 + (Clockwork.at(Clockwork.PACE, z) - at) / 34, 0.45, 2.6)
    at = at + dt * 29.97003 * rate
    ConceptLoop.toy_frame = at < 1620 and at or nil
end
function Clockwork.arch(visible)
    for i = 1, 3 do StageScene.SetPropVisible(Clockwork[i][1], visible) end
end
function Clockwork.visible(visible)
    if not visible then StageScene.SetPuff() end
    for _, toy in ipairs(Clockwork) do StageScene.SetPropVisible(toy[1], visible) end
    StageScene.SetPropVisible("Toy_UFO_1F", visible)
    StageScene.SetPropVisible("Toy_UFO_1G", visible)
    StageScene.SetPropVisible("Toy_UFO_1F_BulbRing", visible)
    StageScene.SetPropVisible("Toy_UFO_1G_BulbRing", visible)
end
function Clockwork.tick(t, audible, knocked)
    local tau = 2.0 * math.pi
    local room = Clockwork.power
    Clockwork.power = Clockwork.lamps or room
    local elapsed = ConceptLoop.arch_start and math.max(0, t - ConceptLoop.arch_start) or
                    (ConceptLoop.forced_hold and t or 0)
    local at_arch = ConceptLoop.phase == "toys" or (ConceptLoop.phase == "corridor" and ConceptLoop.arch_start)
    local reveal = ConceptLoop.toy_reveal or 0.0
    for _, toy in ipairs(Clockwork) do
        local name, light, x0, z0 = toy[1], toy[2], toy[3], toy[4]
        local heading, rate, phase, scale = math.rad(toy[5]), toy[6], toy[7], toy[8]
        local span, k = toy[9], math.rad(toy[10]) / toy[9]
        local robot = toy.tick
        local stride = (robot and 0.036 or 0.021) * scale
        local cycle = elapsed * (2.0 * stride * rate / span) + tau * phase
        local distance = span * math.sin(cycle)
        local a = heading + distance * k
        local x = x0 + (math.cos(heading) - math.cos(a)) / k
        local z = z0 + (math.sin(a) - math.sin(heading)) / k
        local motor = distance / (2.0 * stride) + phase
        local march = ConceptLoop.toy_frame and Clockwork.MARCH[name]
        local late = march and march[1] - ConceptLoop.toy_frame or 0
        if late > 0 then
            local out = late * march[2]
            if march[4] and late > march[4] then out = march[4] * march[2] + (late - march[4]) * march[5] end
            x = math.min(x + out, 3.2)
            motor = motor + (march[3] and -out or out) / (2.0 * stride)
            if march[3] then a = lerp(a, math.rad(march[3]), smoothstep(late / 26)) end
        end
        local yaw = math.deg(a)
        local roll = -math.sin(tau * motor) * (robot and 4.6 or 5.2)
        local support = robot and (light == "1F_Robot1" and 0.053 or 0.048) or (light and 0.051 or 0.039)
        if light == "1F_Cyan" then support = 0.057 end
        local y = scale * (0.0006 + math.abs(math.sin(math.rad(roll))) * support)
        if knocked and light == "1F_Robot1" then
            StageScene.SetPropTint(name, 0.14, 0.15, 0.19, 1)
            local hit = ConceptLoop.robot_hit
            if not hit then
                hit = { t, x, z, yaw, motor, roll }
                ConceptLoop.robot_hit = hit
            end
            local age = t - hit[1]
            local u = clamp(age / 0.40, 0.0, 1.0)
            local impact = math.max(0.0, age - 0.40)
            local brake = smoothstep(clamp(age / 0.087, 0.0, 1.0))
            local stopped = (math.floor(hit[5] * 2) + 0.5) * 0.5
            local pitch = 91.78 * u * (0.27 + 0.73 * u)
                        - 4.8 * math.abs(math.sin(impact * 24)) * math.exp(-impact * 10.5)
            local sn, cs = math.sin(math.rad(pitch)), math.cos(math.rad(pitch))
            local dx, dz = math.sin(math.rad(hit[4])), math.cos(math.rad(hit[4]))
            local slide = scale * (0.045 * (1.0 - cs) + 0.013 * smoothstep(u))
            x, z = hit[2] + dx * slide, hit[3] + dz * slide
            local toe = (0.045 + 0.018 * (1.0 - brake)) * sn - 0.001 * cs
            local chest = 0.063 * sn - 0.146 * cs
            local brow = 0.0599 * sn - 0.251 * cs
            roll = hit[6] * (1.0 - brake)
            y = scale * (math.max(0, toe, chest, brow) + math.abs(math.sin(math.rad(roll))) * support + 0.0006)
            StageScene.SetPropTransform(name, x, y, z, pitch, hit[4], roll, scale, scale, scale)
            StageScene.SetPropAnimFrame(name, (lerp(hit[5], stopped, brake) % 1.0) * 32.0)
            StageScene.SetLightPos("Light_Toy_1F_Robot1_Knocked", x + dx * 0.26, 0.115, z + dz * 0.26)
            Clockwork.mist(light, x, z, dx, dz, 0.35)
            StageScene.SetPuff(10)
        else
            StageScene.SetPropTransform(name, x, y, z, 0.0, yaw, roll, scale, scale, scale)
            StageScene.SetPropAnimFrame(name, (motor % 1.0) * 32.0)
            local dx, dz = math.sin(a), math.cos(a)
            if light then Clockwork.mist(light, x, z, dx, dz, 1, lerp(1, 0.74, smoothstep(late / 26))) end
            if light == "1F_Robot1" then
                local k = (Clockwork.power or 1) * (Clockwork.air or 1)
                local near = 1 - smoothstep(late / 60)
                StageScene.SetPuff(10, x - dx * lerp(0.03, 0.34, near), lerp(0.47, 0.52, near), z - dz * 0.34 + 0.10, lerp(0.21, 0.27, near),
                                   lerp(0.50, 0.190, near) * k, lerp(0.19, 0.060, near) * k, lerp(0.47, 0.240, near) * k, lerp(0.72, 0.95, near))
                Clockwork.face_x, Clockwork.face_z = x + dx * 0.065, z + dz * 0.065
                StageScene.SetPropTint(name, 0.38, 0.35, 0.38, 1.0)
                StageScene.SetLightPos("Light_Toy_1F_Robot1_Cyan", x - dx * 0.213, 0.244, z - dz * 0.213 - 0.098)
                StageScene.SetLightAim("Light_Toy_1F_Robot1_Cyan", 0, -1, 0, 0, 0, 0.551)
                StageScene.SetLightAim("Light_Toy_1F_Robot1_Magenta", 0, -1, 0, 0, 0, 0.561)
                StageScene.SetLightPos("Light_Toy_1F_Robot1_Magenta", x - dx * 0.29, 0.53 * scale, z - dz * 0.29 + 0.119)
                if at_arch then
                    Clockwork.light("Light_Toy_1F_Robot1_Cyan", true, lerp(539, 109, reveal), 0.035, 0.88, 1.00)
                    Clockwork.light("Light_Toy_1F_Robot1_Magenta", true, lerp(296, 204, reveal), 0.86, 0.15, 1.00)
                end
            elseif light then
                if robot then
                    StageScene.SetPropTint(name, 0.25, 0.22, 0.26, 1.0)
                else
                    StageScene.SetPropTint(name, 0.52, 0.53, 0.62, 1.0)
                end
                local lamp = "Light_Toy_" .. light
                local reach = robot and 0.064 or 0.087
                StageScene.SetLightPos(lamp, x + dx * reach, (robot and 0.24 or 0.081) * scale + y, z + dz * reach)
                StageScene.SetLightAim(lamp, dx, -0.52, dz, 0.0, 0.0, robot and 0.72 or 0.70)
                if light == "1G_Blue" then
                    StageScene.SetLightPos(lamp, x + dx * 0.072, 0.096 + y, z + dz * 0.042)
                    StageScene.SetLightScales(lamp, 0.16, 0.89)
                elseif light == "1F_Cyan" and at_arch then
                    local glow = smoothstep(elapsed / 0.67)
                    StageScene.SetLightPos(lamp, x + dx * 0.059, y + 0.105, z + dz * 0.103)
                    StageScene.SetLightAim(lamp, dx, -0.52, dz, 0, 0, 0.78)
                    Clockwork.light(lamp, true, 74 * glow, 0.20, 0.84, 0.74)
                elseif light == "1F_Yellow" and at_arch then
                    StageScene.SetLightAim(lamp, dx, -0.52, dz, 0, 0, 0.70)
                    Clockwork.light(lamp, true, 98 * smoothstep(elapsed / 0.73), 1.0, 0.79, 0.39)
                elseif light == "1F_FarLeft" then
                    local ray = a - math.rad(42.0)
                    local u, v = math.sin(ray), math.cos(ray)
                    StageScene.SetLightPos(lamp, x + u * 0.078, y + 0.053, z + v * 0.078)
                    StageScene.SetLightAim(lamp, u, -0.345, v, 48.0, 18.0, 0.52)
                    if at_arch then
                        local glow = smoothstep(elapsed / 0.87)
                        Clockwork.light(lamp, true, 187.0 * glow, 0.98, 0.98, 0.79)
                    end
                elseif light == "1F_Pink" then
                    if ConceptLoop.phase == "corridor" and at_arch then
                        Clockwork.light(lamp, true, 74, 1.00, 0.24, 0.62)
                    end
                    local shine = (at_arch and 1 or 0) * (1 - smoothstep(late / 14))
                    if ConceptLoop.shot1g_started then shine = shine * (1 - smoothstep((ConceptLoop.collapse_t or 0) / 0.8)) end
                    local beam = a - math.rad(128)
                    local u, v = math.sin(beam), math.cos(beam)
                    StageScene.SetLightPos("Light_Toy_1F_Projector", x + 0.073*u, 0.061 + y, z + 0.073*v)
                    StageScene.SetLightAim("Light_Toy_1F_Projector", u, -0.115, v, 15.0, 5.2, 0.99)
                    Clockwork.light("Light_Toy_1F_Projector", shine > 0, 29.0 * shine, 1.0, 0.72, 0.46)
                    StageScene.SetPropTransform("toy_set_glow_1f1g", x + 0.461*u, 0.004, z + 0.461*v,
                                                0.0, math.deg(beam), 0.0, 1.14, 1.0, 1.39)
                    local glow = 0.44 * shine * (Clockwork.power or 1)
                    StageScene.SetPropTint("toy_set_glow_1f1g", 1.00, 0.96, 0.93, glow)
                end
            end
            if name == "Toy_RedClown_1F" then StageScene.SetPropTint(name, 1.8, 1.4, 1.3, 1.0) end
            if light == "1F_Yellow" and ConceptLoop.phase == "corridor" then
                local glint = smoothstep(((ConceptLoop.hall_cue or 1095) - 1110) / 56) * (1 - (Clockwork.power or 0))
                StageScene.SetLightPos("Light_1E_ToyLamp_PurpleOrb", x - 0.075, 0.144 + y, z - 0.093)
                StageScene.SetLightScales("Light_1E_ToyLamp_PurpleOrb", 0.09, 1)
                StageScene.SetLightAim("Light_1E_ToyLamp_PurpleOrb", 0, -1, 0, 0, 0, 0.31)
                StageScene.SetLight("Light_1E_ToyLamp_PurpleOrb", glint > 0, 48 * glint, 0.48, 0.27, 1)
            elseif name == "Toy_RedClown_1F" and ConceptLoop.phase == "corridor" then
                local glint = smoothstep(((ConceptLoop.hall_cue or 1095) - 1095) / 41) * (1 - (Clockwork.power or 0))
                StageScene.SetLightPos("Light_1E_ToyLamp_PinkOrb", x - 0.03, 0.14 + y, z - 0.08)
                StageScene.SetLightAim("Light_1E_ToyLamp_PinkOrb", 0, -1, 0, 0, 0, 1.35)
                StageScene.SetLight("Light_1E_ToyLamp_PinkOrb", glint > 0, 138 * glint, 1, 0.39, 0.88)
            end
            if robot then
                local step = math.floor(motor * 2.0)
                if audible and toy.last_step and step ~= toy.last_step then
                    local near = light == "1F_Robot1"
                    local part = 1 + (near and 0 or 2) + (step % 2)
                    local gain = (near and 0.53 or 0.28) * (0.78 + 0.19 * math.cos(motor * 1.08))
                    StageScene.PlayAudio("clock_key_" .. part, {x, 0.07, z}, gain, false, "world")
                    if near and step % 2 == 0 then
                        local n = 1 + (ConceptLoop.pawl or 0) % 4
                        ConceptLoop.pawl = n
                        StageScene.PlayAudio("ratchet_" .. n, {x, 0.22, z}, 0.62, false, "world")
                    end
                end
                toy.last_step = step
            end
        end
    end
    local braking = Clockwork.brake_time and math.max(0, t - Clockwork.brake_time) or 0
    local coast = math.min(braking, 0.65)
    local rear_clock = elapsed - braking + coast - coast * coast / 1.30
    for i = 1, 2 do
        local front = i == 1
        local a = front and (elapsed * 0.972 - 2.545) or (rear_clock * -0.64)
        local x = front and (-2.173 + 0.245 * math.sin(a)) or (-3.005 + 0.057 * math.sin(a))
        if front and ConceptLoop.toy_frame then
            local late = math.max(0, 1454 - ConceptLoop.toy_frame)
            x = lerp(x, -2.173, smoothstep(late / 40)) + 0.0065 * late
        end
        local z = front and (17.333 + 0.052 * math.sin(a + 1.15)) or (15.84 + 0.049 * math.cos(a))
        local sc = front and 1.035 or 0.91
        local model = front and "Toy_UFO_1F" or "Toy_UFO_1G"
        local light = front and "Light_Toy_1F_UFO1" or "Light_Toy_1G_UFO2"
        local yaw = (front and 133.0 or 94.0) + math.sin(a) * 14.0
        local tilt, y = -10.5, sc * 0.012
        StageScene.SetPropTransform(model, x, y, z, tilt, yaw, 0.0, sc, sc, sc)
        local ring = front and (30.0 + elapsed * 58.0) or (60.0 + rear_clock * 51.4286)
        local spin = math.rad((ring - yaw) % 360.0)
        local sn, cs = math.sin(math.rad(tilt)), math.cos(math.rad(tilt))
        local pitch = math.asin(sn * math.cos(spin))
        local turn = math.atan2(math.sin(spin), cs * math.cos(spin))
        local bank = math.atan2(sn * math.sin(spin), cs)
        StageScene.SetPropTransform(model .. "_BulbRing", x, y, z,
                                    math.deg(pitch), yaw + math.deg(turn), math.deg(bank), sc, sc, sc)
        local k = (Clockwork.power or 1) * (Clockwork.air or 1)
        if front then
            StageScene.SetPuff(11, x, 0.15, z - 0.03, 0.23, 0.200 * k, 0.170 * k, 0.130 * k, 0.70)
        else
            StageScene.SetPuff(12, x, 0.11, z + 0.02, 0.30, 0.075 * k, 0.100 * k, 0.024 * k, 0.75)
        end
        if front and at_arch then
            StageScene.SetLightPos(light, x + 0.089, lerp(0.124, 0.079, reveal), z - 0.111)
            StageScene.SetLightScales(light, 0.044, 0.61)
            StageScene.SetLightAim(light, 0, 1, 0, 0, 0, lerp(0.384, 0.257, reveal))
            Clockwork.light(light, true, lerp(407, 94, reveal), 0.97, 0.954, 0.564)
        else
            StageScene.SetLightPos(light, x, 0.073, z - 0.056)
            StageScene.SetLightScales(light, 0.72, 0.94)
            StageScene.SetLightAim(light, 0, -1, 0, 0, 0, 0.306)
        end
    end
    Clockwork.power = room
end
local function set_toy_robot_state(knocked)
    local st = knocked and TOY_ROBOT_KNOCKED or TOY_ROBOT_UPRIGHT
    StageScene.SetPropVisible("Toy_Robot_1F", true)
    StageScene.SetPropTransform("Toy_Robot_1F", st.pos[1], st.pos[2], st.pos[3], st.rot[1], st.rot[2], st.rot[3], 1.0, 1.0, 1.0)
    StageScene.SetPropTint("Toy_Robot_1F", 0.14, 0.15, 0.19, 1.0)
end
local apply_toy_shot_lighting
local function load_corridor_1e_lights()
    if ConceptLoop.corridor_1e_cfg then
        return ConceptLoop.corridor_1e_cfg
    end
    local cfg = {
        fps = 29.97003,
        bulb_pos = { 0.0643, 2.7543, 13.558 },
        post_drop_frame = 1331.0,
        keyframes = {},
    }
    local txt = StageScene.ReadConceptFile("corridor_1e_lights.json")
    if txt and #txt > 40 then
        local bx, by, bz = txt:match('"lamp_pos_scene"%s*:%s*%[%s*([%-%.%d]+)%s*,%s*([%-%.%d]+)%s*,%s*([%-%.%d]+)')
        if bx and by and bz then
            cfg.bulb_pos = { tonumber(bx), tonumber(by), tonumber(bz) }
        end
        local pdf = txt:match('"post_flash_darkness"%s*:%s*%b{}')
        if pdf then
            local sf = pdf:match('"start_frame"%s*:%s*([%-%.%d]+)')
            if sf then cfg.post_drop_frame = tonumber(sf) end
        end
        local kf_sec = txt:match('"keyframes"%s*:%s*(%b[])')
        if kf_sec then
            for blk in kf_sec:gmatch('%b{}') do
                local f  = tonumber(blk:match('"frame"%s*:%s*([%-%.%d]+)'))
                local ln = tonumber(blk:match('"lamp_intensity_norm"%s*:%s*([%-%.%d]+)'))
                if f and ln then
                    cfg.keyframes[#cfg.keyframes + 1] = { f, ln }
                end
            end
        end
    end
    if #cfg.keyframes == 0 then
        cfg.keyframes = {
            {1100.0, 0.0}, {1152.0, 0.0}, {1161.0, 0.562}, {1181.0, 0.0},
            {1201.0, 0.680}, {1220.0, 0.340}, {1242.0, 0.0}, {1286.0, 0.0},
            {1287.0, 1.000}, {1325.0, 0.267}, {1331.0, 0.0}, {1450.0, 0.0},
        }
    end
    ConceptLoop.corridor_1e_cfg = cfg
    return cfg
end
local SWARM_BURROW_CLUSTERS = {
    { name = "BurrowHoles_C1_Door2_Leaf",            f0 = 970,  f1 = 996  },
    { name = "BurrowHoles_C2_1D_Wainscot",           f0 = 984,  f1 = 1024 },
    { name = "BurrowHoles_C3_1D_UpperChalkboard",    f0 = 1018, f1 = 1064 },
    { name = "BurrowHoles_C4_1E_Left_NearDoor3",     f0 = 1058, f1 = 1080 },
    { name = "BurrowHoles_C5_1E_Left_Far",           f0 = 1088, f1 = 1108 },
    { name = "BurrowHoles_C6_1E_Right_NearDrawings", f0 = 1058, f1 = 1080 },
    { name = "BurrowHoles_C7_1E_Right_FarCorner",    f0 = 1088, f1 = 1108 },
    { name = "BurrowHoles_C8_Behind",                f0 = 1080, f1 = 1104 },
}
local function hide_all_swarm()
    StageScene.SetSwarm()
    for _, c in ipairs(SWARM_BURROW_CLUSTERS) do
        StageScene.SetPropVisible(c.name, false)
    end
end
local function apply_swarm_frame(motion, lamp_norm, scene_frame)
    if StageScene.SwarmSize() == 0 then
        return false
    end
    if not ConceptLoop.swarm_loaded then
        ConceptLoop.swarm_loaded = true
        Fox.Log("SWARM_EVENT:swarm_loaded")
    end
    local live = not ConceptLoop.forced_hold
    local fi = scene_frame and math.min(motion, 1495.0) or motion
    local wall = live and (motion + 37.0 + 51 * smoothstep((motion - 996) / 54)) or motion
    local wf = live and math.min(wall, 1495.0) or fi
    StageScene.SetPropVisible("wall_worms", false)
    StageScene.SetPropVisible("wall_swarms", false)
    local dusk = live and smoothstep(((scene_frame or fi) - 1290) / 67)
        or (((scene_frame or fi) >= 1331 and (lamp_norm or 0) <= 0.02) and 1 or 0)
    local hue = live and smoothstep(((scene_frame or fi) - 1095) / 60) or 0
    local pale = hue * (1 - dusk)
    StageScene.SetSwarm(motion, wall, lerp(1.18, 0.70, dusk) * (1 - 0.10 * hue + 0.60 * pale), lerp(1.17, 0.70, dusk) * (1 - 0.03 * hue + 0.72 * pale), lerp(1.18, 0.73, dusk) * (1 + 0.92 * pale))
    local x, y, z, rush = StageScene.SwarmRush()
    if x and live and z < 15.05 and ConceptLoop.time >= (ConceptLoop.next_mouth or 0) then
        local px, _, pz = StageScene.GetPlayerPos()
        local d = math.sqrt((px - x) ^ 2 + (1.6 - y) ^ 2 + (pz - z) ^ 2)
        local n = 1 + ((ConceptLoop.mouth_index or 0) + 1 + math.floor(x * 97 + y * 53) % 3) % 5
        ConceptLoop.mouth_index = n
        ConceptLoop.next_mouth = ConceptLoop.time + 0.83 + 0.16 * n
        local gain = 0.52 * rush * (1 - smoothstep((d - 0.54) / 1.16)) * (1 - smoothstep((pz - 12.45) / 2.6))
        if gain > 0.01 then StageScene.PlayAudio("centipede_rush_" .. n, {x, y, z}, gain, false, "world") end
    end
    for _, c in ipairs(SWARM_BURROW_CLUSTERS) do
        local at = c.f0 >= 1050 and wf or fi
        local show = (at >= c.f0 and at <= 1495.0)
        StageScene.SetPropVisible(c.name, show)
        if show then
            local a = smoothstep((at - c.f0) / math.max(1.0, c.f1 - c.f0))
            local dk = lerp(1, 0.45, dusk)
            if c.name == "BurrowHoles_C1_Door2_Leaf" then
                StageScene.SetPropTransform(c.name, -0.022, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropTint(c.name, dk * 0.74, dk * 0.75, dk * 0.79, a)
            else
                StageScene.SetPropTint(c.name, dk, dk, dk, a)
            end
        end
    end
    return true
end
local disable_toy_set_lights
local function apply_corridor_1e_frame(fi)
    local cfg = load_corridor_1e_lights()
    local drop = (fi >= cfg.post_drop_frame)
    local norm = drop and 0.0 or clamp(sample_curve(cfg.keyframes, fi), 0.0, 1.0)
    local is_pan = (not drop) and (fi < 1118.0)
    local is_blackout = (not drop) and (not is_pan) and (norm < 0.04)
    local lit_gate = is_pan and 1.0 or smoothstep((norm - 0.01) / 0.14)
    local steady_k = drop and 0.0 or (is_pan and 0.50 or (lit_gate * lerp(0.57, 1.00, clamp(norm / 0.52, 0.0, 1.0))))
    local flash_k  = drop and 0.0 or smoothstep((norm - 0.58) / 0.42)
    local lamp_on  = (not drop) and (fi >= 1100.0) and (not is_blackout)
    local in_r4 = (fi >= 1095.0 and fi <= 1305.0)
    StageScene.SetPropVisible("set_1e_welcome_letters", not in_r4)
    StageScene.SetPropVisible("set_1e_floor_papers", not in_r4)
    if in_r4 then
        StageScene.SetPropTint("set_1e_extinguisher", 0.36, 0.22, 0.22, 1.0)
    else
        StageScene.SetPropTint("set_1e_extinguisher", 1.0, 1.0, 1.0, 1.0)
    end
    StageScene.SetPropVisible("set_1e_lamp_glow", lamp_on and (not (in_r4 and (is_pan or fi >= 1270.0))))
    StageScene.SetPropVisible("set_1e_lamp_halo", (not in_r4) and lamp_on and (steady_k > 0.50 or flash_k > 0.05))
    if lamp_on then
        local gt = in_r4 and lerp(0.55, 0.45, flash_k) or lerp(0.52, 0.96, math.max(norm, steady_k * 0.55))
        StageScene.SetPropTint("set_1e_lamp_glow", gt, gt * 0.96, gt * 0.86, in_r4 and 0.65 or 1.0)
        StageScene.SetPropTint("set_1e_lamp_halo", gt, gt * 0.94, gt * 0.82, clamp(0.16 + 0.36 * flash_k, 0.0, 0.54))
    end
    local w1200 = smoothstep((fi - 1178.0) / 16.0) * (1.0 - smoothstep((fi - 1206.0) / 16.0))
    local left_lm = drop and 0.0 or (is_pan and 1120.0 or (1960.0 * steady_k + 4100.0 * flash_k))
    StageScene.SetLightPos("Light_Window1_DaylightKey", -0.25, 2.02, 8.55)
    StageScene.SetLightAim("Light_Window1_DaylightKey", 0.92, -0.18, 0.14, 142.0, 92.0, 8.8)
    StageScene.SetLight("Light_Window1_DaylightKey", left_lm > 1.0, left_lm,
                        lerp(0.86, 1.00, flash_k), lerp(0.93, 0.99, flash_k), lerp(0.98, 0.98, flash_k))
    local pan_fill = is_pan and lerp(820.0, 200.0, smoothstep((fi - 1100.0) / 18.0)) or 0.0
    StageScene.SetLightPos("Light_Window1_SkyBounce", -0.35, 1.75, 5.85)
    StageScene.SetLight("Light_Window1_SkyBounce", pan_fill > 1.0, pan_fill, 0.68, 0.84, 0.96)
    local flr_lm2 = (drop or is_blackout) and 0.0 or (is_pan and 340.0 or (in_r4 and (lerp(110.0, 20.0, flash_k) * steady_k + 260.0 * w1200) or (1750.0 * steady_k + 2200.0 * flash_k)))
    StageScene.SetLightPos("Light_Window1_FloorBounce", 0.06, 1.24, 11.35)
    StageScene.SetLightScales("Light_Window1_FloorBounce", 1.0, 1.0)
    StageScene.SetLightAim("Light_Window1_FloorBounce", 0.0, -1.0, 0.0, 126.0, 88.0, 6.5)
    StageScene.SetLight("Light_Window1_FloorBounce", flr_lm2 > 1.0, flr_lm2,
                        lerp(0.98, 1.00, flash_k), lerp(0.88, 0.98, flash_k), lerp(0.72, 0.94, flash_k))
    StageScene.SetLightPos("L_window_bounce", -0.85, 1.95, 2.10)
    StageScene.SetLight("L_window_bounce", true, is_blackout and 120.0 or 1650.0, 0.72, 0.86, 1.00)
    StageScene.SetLightPos("L_right_near_fill", 0.00, 1.55, -0.45)
    StageScene.SetLight("L_right_near_fill", true, is_blackout and 40.0 or 420.0, 0.68, 0.82, 0.96)
    StageScene.SetLightPos("L_seg1_ambient", -0.12, (in_r4 and is_pan) and 1.38 or (in_r4 and lerp(2.02, 2.26, flash_k) or 2.12), 11.15)
    local amb_cor_lm = drop and 0.0 or (is_pan and (in_r4 and 520.0 or 1000.0) or ((in_r4 and (1950.0 * (1.0 + 0.35 * w1200)) or 3200.0) * steady_k + (in_r4 and 650.0 or 2500.0) * flash_k))
    StageScene.SetLight("L_seg1_ambient", amb_cor_lm > 1.0, amb_cor_lm,
                        1.00, lerp(0.95, 1.00, flash_k), lerp(0.84, 0.98, flash_k))
    StageScene.SetLightPos("Light_Corridor_MidFill", 0.24, 1.24, 10.55)
    StageScene.SetLightAim("Light_Corridor_MidFill", 0.0, -1.0, 0.0, 128.0, 90.0, 6.5)
    local mid_lm = (drop or is_blackout) and 0.0 or (is_pan and 440.0 or (in_r4 and (lerp(130.0, 20.0, flash_k) * steady_k + 320.0 * w1200) or (2400.0 * steady_k + 2600.0 * flash_k)))
    StageScene.SetLight("Light_Corridor_MidFill", mid_lm > 1.0, mid_lm,
                        lerp(0.98, 1.00, flash_k), lerp(0.90, 0.98, flash_k), lerp(0.74, 0.94, flash_k))
    local drop_near_turn = drop and smoothstep((fi - 1375.0) / 75.0) or 0.0
    local far_lm = drop and lerp(220.0, 130.0, drop_near_turn) or (is_blackout and 340.0 or (is_pan and (in_r4 and 460.0 or 1050.0) or (740.0 * steady_k + 1250.0 * flash_k)))
    StageScene.SetLightPos("Light_Corridor_FarGloom", 0.06, 1.95, 14.35)
    StageScene.SetLightScales("Light_Corridor_FarGloom", 1.0, 1.0)
    StageScene.SetLightAim("Light_Corridor_FarGloom", 0.0, -1.0, 0.0, 170.0, 75.0, 14.0)
    StageScene.SetLight("Light_Corridor_FarGloom", far_lm > 1.0, math.max(0.0, far_lm),
                        lerp(0.74, 0.98, math.max(steady_k, flash_k)), lerp(0.84, 0.98, math.max(steady_k, flash_k)), lerp(0.96, 0.98, steady_k))
    local lamp_lm = drop and 0.0 or (is_pan and (in_r4 and 120.0 or 620.0) or ((in_r4 and 920.0 or 1380.0) * steady_k + (in_r4 and 1350.0 or 6800.0) * flash_k))
    StageScene.SetLightScales("L_seg1_bulb", 1.0, 1.0)
    StageScene.SetLightAim("L_seg1_bulb", 0.0, 0.0, 0.0, 0.0, 0.0, 10.5)
    StageScene.SetLightPos("L_seg1_bulb", cfg.bulb_pos[1], in_r4 and lerp(2.05, 1.98, flash_k) or cfg.bulb_pos[2], in_r4 and lerp(13.20, 12.60, flash_k) or cfg.bulb_pos[3])
    StageScene.SetLight("L_seg1_bulb", lamp_lm > 1.0, lamp_lm, 1.00, lerp(0.95, 0.99, flash_k), lerp(0.84, 0.98, flash_k))
    local show_pink_lamp = (fi >= 1090.0 and fi <= 1450.0)
    local show_purple_lamp = (fi >= 1220.0 and fi <= 1450.0)
    StageScene.SetPropVisible("set_1e_toylamp_pink", show_pink_lamp)
    StageScene.SetPropVisible("set_1e_toylamp_purple", show_purple_lamp)
    StageScene.SetPropVisible("set_1e_pink_orb_halo", show_pink_lamp and in_r4)
    if show_pink_lamp then
        if in_r4 then
            StageScene.SetPropTint("set_1e_toylamp_pink", 0.26, 0.025, 0.24, 1.0)
            local ht = is_pan and 1.15 or lerp(0.85, 1.10, flash_k)
            StageScene.SetPropTint("set_1e_pink_orb_halo", 1.00 * ht, 0.14 * ht, 0.88 * ht, 0.95)
        else
            StageScene.SetPropTint("set_1e_toylamp_pink", 1.0, 1.0, 1.0, 1.0)
        end
    end
    if show_purple_lamp then
        local pt = drop and 0.85 or lerp(0.45, 0.78, smoothstep((fi - 1220.0) / 67.0))
        StageScene.SetPropTint("set_1e_toylamp_purple", pt, pt, pt, 1.0)
    end
    if drop then
        apply_toy_shot_lighting({ S03_1F = true, S03_1F_ENTRY = false })
        StageScene.SetLight("Light_Toy_1F_FarLeft",        true, 128.0, 1.00, 0.86, 0.59)
        StageScene.SetLight("Light_Toy_1F_Yellow",         true, 173.0, 1.00, 0.76, 0.32)
        StageScene.SetLight("Light_Toy_1F_Cyan",           true, 168.0, 0.36, 0.96, 0.82)
        StageScene.SetLight("Light_Toy_1F_Robot1_Magenta", true, 520.0, 1.00, 0.34, 0.86)
        StageScene.SetLight("Light_Toy_1F_Robot1_Cyan",    true, 220.0, 0.24, 0.72, 1.00)
        StageScene.SetLight("Light_Corridor_1F_CoolBounce", true, 380.0, 0.74, 0.62, 0.94)
        StageScene.SetLight("Light_1E_ToyLamp_PinkOrb",   show_pink_lamp,   show_pink_lamp and 42.0 or 0.0, 1.00, 0.72, 0.94)
        StageScene.SetLight("Light_1E_ToyLamp_PurpleOrb", show_purple_lamp, show_purple_lamp and 26.0 or 0.0, 0.76, 0.36, 1.00)
        StageScene.SetLightPos("Light_Toy_1F_Pink", -0.46, 0.36, 15.95)
        StageScene.SetLightAim("Light_Toy_1F_Pink", 0.0, -1.0, 0.0, 0.0, 0.0, 9.5)
        StageScene.SetLight("Light_Toy_1F_Pink", true, lerp(55.0, 140.0, drop_near_turn), 1.00, 0.56, 0.90)
        StageScene.SetPropVisible("toy_set_haze_purple", true)
        StageScene.SetPropTint("toy_set_haze_purple", 0.98, 0.58, 1.00, 0.90)
    else
        Clockwork.arch(false)
        disable_toy_set_lights()
        StageScene.SetPropVisible("toy_set_glow_1f1g", false)
        StageScene.SetPropVisible("toy_set_haze_purple", false)
        local pink_lm = show_pink_lamp and (in_r4 and (is_pan and 34.0 or (24.0 + 12.0 * flash_k)) or (is_pan and 46.0 or (12.0 + 10.0 * flash_k))) or 0.0
        local purp_lm = show_purple_lamp and lerp(8.0, 18.0, smoothstep((fi - 1220.0) / 67.0)) or 0.0
        StageScene.SetLight("Light_1E_ToyLamp_PinkOrb",   show_pink_lamp,   pink_lm, 1.00, in_r4 and 0.24 or 0.76, in_r4 and 0.88 or 0.95)
        StageScene.SetLight("Light_1E_ToyLamp_PurpleOrb", show_purple_lamp, purp_lm, 0.76, 0.36, 1.00)
    end
    apply_fog(FOG_1E)
    apply_look(LOOK_1E, false)
    if drop then
        StageScene.SetFilmicGrade(0.92, 1.04, 0.34, 0.94, 0.90, 0.95, 1.02, 1.02, 0.99, 0.94, 0.002, 0.003, 0.004)
    else
        local dof_1e_f = lerp(7.8, 6.2, smoothstep((fi - 1100.0) / 187.0))
        StageScene.SetDof(true, dof_1e_f, 2.85, 38.0, false, 0.0)
    end
    local bw = drop and 1.85 or lerp(1.22, 1.95, flash_k)
    StageScene.SetBloom(bw, drop and 0.64 or lerp(0.96, 0.88, flash_k), drop and 2.45 or lerp(1.90, 2.50, flash_k))
    local ev
    if drop then
        local w1340 = 1.0 - smoothstep((fi - 1340.0) / 35.0)
        ev = lerp(-1.46, -0.78, smoothstep((fi - 1340.0) / 110.0)) - 0.34 * w1340
    elseif is_pan then
        ev = -1.00
    else
        local ev_1160 = (1.0 - smoothstep((fi - 1175.0) / 25.0)) * 0.62
        local ev_1200 = w1200 * 0.78
        local ev_1220 = smoothstep((fi - 1190.0) / 20.0) * (1.0 - smoothstep((fi - 1240.0) / 25.0)) * (-0.04)
        ev = lerp(-1.24, -1.16, steady_k) + ev_1160 + ev_1200 + ev_1220 + 0.08 * flash_k
    end
    local drop_soft = lerp(0.58, 0.48, smoothstep((fi - 1350.0) / 40.0))
    local soft_1e = is_pan and 0.75 or (drop and drop_soft or lerp(0.58, 0.44, flash_k))
    StageScene.SetLens(LOOK_1E.ca, LOOK_1E.vig, soft_1e)
    local amb = drop and lerp(0.0058, 0.0048, drop_near_turn) or (is_pan and 0.0110 or (0.0090 * steady_k + 0.028 * flash_k))
    StageScene.SetGrade(lerp(0.92, 0.99, steady_k), lerp(0.96, 0.99, steady_k), lerp(1.04, lerp(0.95, 1.00, flash_k), steady_k),
                        ev, 0.56, 0.90, amb * 0.94, amb * 0.98, amb * 1.06, 0.82, true)
    apply_swarm_frame(fi, norm)
end
local function update_toy_ufo_rings(val, is_frame)
    local y1, y2
    if is_frame then
        y1 = (30.0 + ((val - 1600.0) / 29.97) * 58.0) % 360.0
        y2 = (60.0 + ((val - 1797.0) / 29.97) * 51.4286) % 360.0
    else
        y1 = (30.0 + val * 58.0) % 360.0
        y2 = (60.0 + val * 51.4286) % 360.0
    end
    StageScene.SetPropTransform("Toy_UFO_1F_BulbRing", TOY_UFO_1F_POS[1], TOY_UFO_1F_POS[2], TOY_UFO_1F_POS[3], 0.0, y1, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropTransform("Toy_UFO_1G_BulbRing", TOY_UFO_1G_POS[1], TOY_UFO_1G_POS[2], TOY_UFO_1G_POS[3], 0.0, y2, 0.0, 1.0, 1.0, 1.0)
end
disable_toy_set_lights = function()
    StageScene.SetLight("Light_Toy_1F_Projector", false, 0.0, 1.0, 0.75, 0.41)
    for _, spec in ipairs(TOY_SET_LIGHT_SPECS) do
        StageScene.SetLight(spec.name, false, 0.0, spec.col[1], spec.col[2], spec.col[3])
    end
    StageScene.SetLight("Light_1G_WarmFlash_Spot", false, 0.0, 1.00, 0.78, 0.48)
    StageScene.SetLight("Light_1E_ToyLamp_PinkOrb", false, 0.0, 1.00, 0.42, 0.88)
    StageScene.SetLight("Light_1E_ToyLamp_PurpleOrb", false, 0.0, 0.68, 0.22, 1.00)
end
apply_toy_shot_lighting = function(active_tags)
    Clockwork.arch(true)
    StageScene.SetLightPos("Light_Toy_1F_Cyan", 0.02, 0.11, 15.60)
    StageScene.SetLightPos("Light_Toy_1F_Pink", -2.22, 0.11, 15.99)
    StageScene.SetLightPos("Light_Toy_1F_Robot1_Cyan", -1.3462, 0.16, 16.2181)
    StageScene.SetLightPos("Light_Toy_1F_Robot1_Magenta", -1.4062, 0.32, 16.3281)
    for _, spec in ipairs(TOY_SET_LIGHT_SPECS) do
        local on = false
        for tag, enabled in pairs(active_tags) do
            if enabled and spec.shots[tag] then on = true; break end
        end
        Clockwork.light(spec.name, on, on and spec.lm or 0.0, spec.col[1], spec.col[2], spec.col[3])
    end
    local is_1i = active_tags.S06_1I == true
    local is_1g = active_tags.S04_1G == true
    local is_1f = active_tags.S03_1F == true
    local is_1f1g = (is_1f or is_1g)
    local night = is_1f1g and not is_1i
    local paint = night and 0.43 or 1.0
    StageScene.SetPropTint("pt_toy_door_leaf", paint, paint, paint, 1.0)
    StageScene.SetPropTint("pt_toy_door_frame", paint, paint, paint, 1.0)
    StageScene.SetPropVisible("toy_set_glow_1f1g", night)
    StageScene.SetPropTint("toy_set_glow_1f1g", is_1g and 0.55 or 1.00, is_1g and 0.55 or 1.00, is_1g and 0.55 or 1.00, 1.0)
    StageScene.SetPropVisible("toy_set_haze_purple", is_1f1g and not is_1i)
    StageScene.SetPropTint("toy_set_haze_purple", 0.85, 0.55, 1.0, is_1g and 0.85 or 0.32)
    StageScene.SetPropVisible("toy_set_glow_1i", is_1i)
    StageScene.SetPropVisible("toy_set_haze_grey1i", is_1i)
    if is_1i then
        local t_ph = (ConceptLoop.time or 0.0) * 1.4
        StageScene.SetVolSmoke(2.40, 0.45, 0.24, 16.65, 6.80, 0.72, 2.25, 1.85, 0.0,
                               0.52, 0.54, 0.56, 0.014, 0.65, 1.65, t_ph)
    elseif is_1f and not is_1g then
        local t_ph = (ConceptLoop.time or 0.0) * 0.9
        StageScene.SetVolSmoke(1.95, -2.05, 0.46, 16.48, 1.75, 0.56, 1.20, 2.60, 0.0,
                               0.66, 0.46, 1.00, 0.012, 3.20, 1.65, t_ph)
    else
        StageScene.SetVolSmoke(0.0)
    end
    if is_1i then
        StageScene.SetPropTint("toy_set_haze_grey1i", 0.48, 0.52, 0.56, 0.82)
        StageScene.SetPropTint("toy_set_glow_1i", 0.96, 0.92, 0.82, 0.85)
        StageScene.SetLight("Light_Toy_1F_FarLeft",        true, 260.0, 0.42, 0.96, 0.54)
        StageScene.SetLight("Light_Toy_1F_Yellow",         true, 440.0, 1.00, 0.76, 0.24)
        StageScene.SetLight("Light_Toy_1F_Cyan",           true, 540.0, 0.22, 0.92, 0.96)
        StageScene.SetLight("Light_Toy_1F_UFO1",           true, 460.0, 0.46, 0.98, 0.64)
        StageScene.SetLight("Light_Toy_1F_Pink",           true, 680.0, 1.00, 0.26, 0.68)
        StageScene.SetLight("Light_Toy_1F_Robot1_Knocked", true, 620.0, 0.92, 0.30, 0.98)
        StageScene.SetLight("Light_Toy_1G_Violet",         true, 240.0, 0.66, 0.28, 1.00)
        StageScene.SetLight("Light_Toy_1G_UFO2",           true, 280.0, 0.34, 0.96, 0.52)
        StageScene.SetLightPos("Light_1I_Doorway1E_Spill", 0.28, 2.05, 14.95)
        StageScene.SetLightAim("Light_1I_Doorway1E_Spill", -0.20, -0.32, -0.92, 92.0, 56.0, 3.0)
        StageScene.SetLight("Light_1I_Doorway1E_Spill", true, 4200.0, 1.00, 0.96, 0.86)
        StageScene.SetLightPos("Light_1I_CorridorFill", -1.60, 2.25, 16.54)
        StageScene.SetLightAim("Light_1I_CorridorFill", -0.50, -0.86, 0.0, 148.0, 96.0, 7.5)
        StageScene.SetLight("Light_1I_CorridorFill", true, 24.0, 0.46, 0.58, 0.72)
        StageScene.SetLightPos("L_ambush_flash", 1.15, 1.45, 16.40)
        StageScene.SetLightAim("L_ambush_flash", -0.78, -0.60, -0.14, 46.0, 24.0, 2.35)
        StageScene.SetLight("L_ambush_flash", true, 1650.0, 1.00, 0.90, 0.76)
        StageScene.SetLightPos("L_kneeling_rim", 1.40, 0.95, 16.45)
        StageScene.SetLightAim("L_kneeling_rim", -0.88, -0.44, -0.10, 44.0, 22.0, 2.25)
        StageScene.SetLight("L_kneeling_rim", true, 920.0, 0.96, 0.86, 0.74)
    end
    if ConceptLoop.forced_hold then set_toy_robot_state(is_1i) end
end
local function apply_s06_1i_chase_look(fi)
    local fog_1960 = fi and sample_curve({
        {1948.0, 0.0}, {1952.0, 0.0}, {1954.0, 0.85}, {1960.0, 1.00}, {1970.0, 0.35}, {1976.0, 0.0}, {1985.0, 0.0},
    }, fi) or 0.0
    local spill_1950_75 = fi and sample_curve({
        {1948.0, 1.0}, {1950.0, 0.18}, {1960.0, 0.14}, {1970.0, 0.10}, {1976.0, 1.0}, {1985.0, 1.0},
    }, fi) or 1.0
    if spill_1950_75 < 0.99 then
        StageScene.SetLight("Light_1I_Doorway1E_Spill", true, 4200.0 * spill_1950_75, 1.00, 0.96, 0.86)
        StageScene.SetLight("Light_1I_CorridorFill", true, 24.0 * lerp(0.55, 1.0, spill_1950_75), 0.46, 0.58, 0.72)
    end
    if fog_1960 > 0.01 then
        local far_dim = lerp(1.0, 0.12, fog_1960)
        StageScene.SetLight("Light_Toy_1G_Violet", true, 240.0 * far_dim, 0.66, 0.28, 1.00)
        StageScene.SetLight("Light_Toy_1G_UFO2",   true, 280.0 * far_dim, 0.34, 0.96, 0.52)
        StageScene.SetLight("Light_Toy_1F_FarLeft",true, 260.0 * far_dim, 0.42, 0.96, 0.54)
        StageScene.SetLight("Light_Toy_1F_Yellow", true, 440.0 * far_dim, 1.00, 0.76, 0.24)
        StageScene.SetLight("Light_Toy_1F_Cyan",   true, 540.0 * far_dim, 0.22, 0.92, 0.96)
    end
    StageScene.SetAtmosphere(lerp(0.068, 0.185, fog_1960),
                             lerp(0.50, 0.52, fog_1960),
                             lerp(0.58, 0.56, fog_1960),
                             lerp(0.68, 0.60, fog_1960),
                             lerp(0.45, 0.65, fog_1960),
                             lerp(9.5, 4.4, fog_1960),
                             0.010, 0.013, 0.018)
    apply_look(LOOK_HSH_CHASE, false)
    StageScene.SetHaze(lerp(0.042, 0.145, fog_1960), LOOK_HSH_CHASE.h_an, 0.34,
                       lerp(9.5, 4.6, fog_1960), 0.0, 0.64, 0.74, 0.84)
    if fog_1960 > 0.01 then
        local t_ph = (ConceptLoop.time or 0.0) * 1.4
        StageScene.SetVolSmoke(lerp(2.40, 5.40, fog_1960), -0.40, lerp(0.24, 0.65, fog_1960), 16.50,
                               7.20, lerp(0.72, 1.65, fog_1960), 2.35, 1.85, 0.0,
                               0.62, 0.64, 0.66, 0.022, 0.65, 1.65, t_ph)
    end
    StageScene.SetBloom(2.15, 0.52, 2.75)
    local ev_1i = fi and sample_curve({
        {1948.0, 0.14}, {1950.0, 0.08}, {1952.0, 0.08}, {1960.0, 0.28}, {1970.0, -0.08}, {1978.0, 0.06}, {1985.0, 0.06}, {2008.0, -1.04}, {2022.0, -1.04},
    }, fi) or -0.45
    local soft_1i = fi and sample_curve({
        {1947.0, 0.50}, {1950.0, 0.00}, {1960.0, 0.00}, {1970.0, 0.00}, {1978.0, 0.50}, {1985.0, 0.50}, {2008.0, 0.42}, {2022.0, 0.42},
    }, fi) or 0.50
    local smear_px_1i = fi and sample_curve({
        {1947.0, 0.0}, {1950.0, 6.0}, {1960.0, 6.2}, {1970.0, 6.0}, {1976.0, 0.0}, {1985.0, 0.0},
    }, fi) or 0.0
    local smear_ang_1i = fi and sample_curve({
        {1947.0, 0.0}, {1950.0, 8.0}, {1960.0, -40.0}, {1970.0, -28.0}, {1976.0, 0.0}, {1985.0, 0.0},
    }, fi) or 0.0
    StageScene.SetLens(LOOK_HSH_CHASE.ca, LOOK_HSH_CHASE.vig, soft_1i, smear_px_1i, smear_ang_1i)
    StageScene.SetGrade(0.95, 0.98, 1.04, ev_1i, 0.56, 0.90, 0.007, 0.009, 0.013, 0.88, true)
end
local function set_far_corridor_hidden(hidden)
    if hidden then
        StageScene.SetVolSmoke(0.0)
        StageScene.SetPropTint("set_1e_static", 0.025, 0.030, 0.040, 1.0)
        StageScene.SetPropTint("pt_door3_frame", 0.03, 0.03, 0.04, 1.0)
        StageScene.SetPropTint("pt_door3_leaf", 0.03, 0.03, 0.04, 1.0)
        StageScene.SetPropVisible("toy_set_static", false)
        Clockwork.visible(false)
        StageScene.SetPropVisible("pt_toy_door_frame", false)
        StageScene.SetPropVisible("pt_toy_door_leaf", false)
        StageScene.SetPropVisible("toy_set_glow_static", false)
        StageScene.SetPropVisible("toy_set_glow_1f1g", false)
        StageScene.SetPropVisible("toy_set_haze_purple", false)
        StageScene.SetPropVisible("toy_set_glow_1i", false)
        StageScene.SetPropVisible("toy_set_haze_grey1i", false)
        StageScene.SetPropVisible("Toy_Robot_1F", false)
        StageScene.SetPropVisible("Toy_Robot_1F_Knocked", false)
        StageScene.SetPropVisible("set_1e_lamp_glow", false)
        StageScene.SetPropVisible("set_1e_lamp_halo", false)
        StageScene.SetPropVisible("set_1e_toylamp_pink", false)
        StageScene.SetPropVisible("set_1e_toylamp_purple", false)
        StageScene.SetPropVisible("set_1e_pink_orb_halo", false)
        Clockwork.arch(false)
        disable_toy_set_lights()
    else
        StageScene.SetPropTint("set_1e_static", 1.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTint("pt_door3_frame", 0.68, 0.65, 0.62, 1.0)
        StageScene.SetPropTint("pt_door3_leaf", 1.0, 1.0, 1.0, 1.0)
        StageScene.SetPropVisible("set_1e_toylamp_pink", true)
        StageScene.SetPropVisible("set_1e_toylamp_purple", true)
        Clockwork.arch(true)
        StageScene.SetPropVisible("toy_set_static", true)
        Clockwork.visible(true)
        StageScene.SetPropVisible("pt_toy_door_frame", true)
        StageScene.SetPropVisible("pt_toy_door_leaf", true)
        StageScene.SetPropVisible("toy_set_glow_static", true)
        StageScene.SetPropVisible("toy_set_glow_1f1g", true)
        if not ConceptLoop.toy_robot_knocked then
            StageScene.SetPropVisible("Toy_Robot_1F", true)
        end
    end
end
local function reset_door_reflections()
    StageScene.SetLight("L_1c_return", false, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetLight("L_1c_sheen", false, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetLight("L_1c_glass", false, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetLightScales("L_ambush_flash", 1.0, 1.0)
    StageScene.SetLightScales("L_door2_room", 1.0, 1.0)
    StageScene.SetLightScales("L_door2_front", 1.0, 1.0)
    StageScene.SetLightScales("L_1c_gloss", 1.0, 0.0)
    StageScene.SetLightScales("L_seg1_bulb", 1.0, 1.0)
end
local function reset_default_lights()
    reset_door_reflections()
    StageScene.SetLightPos("Light_Window1_DaylightKey", -0.84, 2.02, 2.02)
    StageScene.SetLightAim("Light_Window1_DaylightKey", 0.86, -0.22, 0.46, 112.0, 68.0, 5.8)
    StageScene.SetLight("Light_Window1_DaylightKey", true,  6200.0, 0.86, 0.92, 1.00)
    StageScene.SetLightPos("Light_Window1_SkyBounce",   -0.78, 1.96, 2.02)
    StageScene.SetLightAim("Light_Window1_SkyBounce",    0.92, -0.28, 0.24, 120.0, 74.0, 7.0)
    StageScene.SetLight("Light_Window1_SkyBounce",   true,  3200.0, 0.82, 0.90, 1.00)
    StageScene.SetLightPos("Light_Window1_FloorBounce", 0.15, 0.06, 2.35)
    StageScene.SetLightAim("Light_Window1_FloorBounce", -0.62, 0.74, 0.26, 92.0, 60.0, 8.2)
    StageScene.SetLight("Light_Window1_FloorBounce", true,   600.0, 0.78, 0.88, 1.00)
    StageScene.SetLightScales("Light_Window1_FloorBounce", 0.0, 1.0)
    StageScene.SetLightPos("Light_Corridor_MidFill", -0.28, 1.78, 4.75)
    StageScene.SetLightAim("Light_Corridor_MidFill", 0.52, -0.78, 0.34, 155.0, 105.0, 6.8)
    StageScene.SetLight("Light_Corridor_MidFill",    true,  1650.0, 0.68, 0.84, 1.00)
    StageScene.SetLightPos("Light_Corridor_FarGloom", -1.01, 2.05, 2.42)
    StageScene.SetLightAim("Light_Corridor_FarGloom", -0.10, -0.30, 0.95, 170.0, 120.0, 1.3)
    StageScene.SetLightScales("Light_Corridor_FarGloom", 0.0, 1.0)
    StageScene.SetLight("Light_Corridor_FarGloom",   true,  2200.0, 0.90, 0.96, 1.00)
    StageScene.SetLight("Light_Door2_InteriorWarm", false,     0.0, 1.00, 0.82, 0.62)
    StageScene.SetLight("L_seg1_ambient",           false,     0.0, 0.70, 0.91, 0.95)
    StageScene.SetLight("L_door2_room",    false,     0.0, 1.00, 0.94, 0.84)
    StageScene.SetLightPos("L_door2_room", 1.46, 1.75, 6.24)
    StageScene.SetLightAim("L_door2_room", -0.04, -0.99, -0.06, 66.0, 38.0, 3.8)
    StageScene.SetLightPos("L_door2_daylight", -0.32, 1.52, 5.20)
    StageScene.SetLightAim("L_door2_daylight", 0.46, -0.84, 0.28, 148.0, 96.0, 5.6)
    StageScene.SetLight("L_door2_daylight", true,   1250.0, 0.76, 0.88, 1.00)
    StageScene.SetLight("L_door2_p1c_fill",false,     0.0, 0.86, 0.94, 0.98)
    StageScene.SetLightPos("L_door2_p1c_fill", -0.55, 1.45, 5.85)
    StageScene.SetLightAim("L_door2_p1c_fill", 0.92, -0.18, 0.34, 78.0, 48.0, 5.2)
    StageScene.SetLight("L_door2_front",   false,     0.0, 1.00, 0.95, 0.86)
    StageScene.SetLight("L_seg1_bulb",     false,     0.0, 1.00, 0.96, 0.90)
    StageScene.SetPropVisible("set_1e_lamp_glow", false)
    StageScene.SetPropVisible("set_1e_lamp_halo", false)
    StageScene.SetLight("L_toy_robot",     false,     0.0, 0.80, 0.42, 1.00)
    StageScene.SetLight("L_toy_cyan",      false,     0.0, 0.34, 0.94, 1.00)
    StageScene.SetLight("L_toy_orange",    false,     0.0, 1.00, 0.52, 0.26)
    StageScene.SetLight("L_kneeling_rim",  false,     0.0, 0.72, 0.78, 1.00)
    StageScene.SetLight("L_1g_flash",      false,     0.0, 1.00, 0.90, 0.76)
    StageScene.SetLight("L_1g_slug_olive", false,     0.0, 0.32, 0.62, 0.30)
    StageScene.SetLight("L_1g_toy_purple", false,     0.0, 0.62, 0.36, 1.00)
    StageScene.SetLight("L_1g_toy_green",  false,     0.0, 0.42, 1.00, 0.36)
    StageScene.SetLight("L_ambush_flash",  false,     0.0, 0.88, 0.94, 0.98)
    disable_toy_set_lights()
    StageScene.SetLight("L_seg3_bulb1",    true,    460.0, 0.92, 0.96, 1.00)
    StageScene.SetLight("L_seg3_bulb2",    true,    380.0, 0.92, 0.96, 1.00)
    StageScene.SetLight("L_exhaust_fans",  true,    480.0, 0.64, 0.90, 1.00)
    StageScene.SetLight("L_exhaust_fan_L", true,    480.0, 0.64, 0.90, 1.00)
    StageScene.SetLight("L_exhaust_fan_R", true,    480.0, 0.64, 0.90, 1.00)
    StageScene.SetLight("L_stairs_bulb",   true,    360.0, 1.00, 0.88, 0.72)
    StageScene.SetLight("L_stairs_mid",    true,    220.0, 0.96, 0.90, 0.80)
end
local function reset_default_props()
    local m = ConceptLoop.markers
    set_far_corridor_hidden(true)
    StageScene.SetPropVisible("open_set_far_wall", true)
    StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", true)
    StageScene.SetPropVisible("open_set_glow", true)
    StageScene.SetPropTint("open_set_glow", 0.84, 0.89, 0.94, 0.68)
    StageScene.SetPropVisible("open_set_haze", true)
    StageScene.SetPropTint("open_set_haze", 0.78, 0.86, 0.92, 0.58)
    StageScene.SetPropVisible("open_set_door2_haze", true)
    StageScene.SetPropTint("open_set_door2_haze", 0.82, 0.88, 0.94, 0.62)
    StageScene.SetPropVisible("door2", true)
    StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropTint("door2", 0.30, 0.46, 0.66, 1.0)
    StageScene.SetPropTint("pt_door2_frame", 0.24, 0.32, 0.41, 1.0)
    StageScene.SetPropVisible("purple_ball", true)
    StageScene.SetPropTransform("purple_ball", 0.9293, 0.098, 6.0781, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("green_ball", false)
    StageScene.SetPropVisible("head_jumpscare", false)
    StageScene.SetPropTransform("head_jumpscare", m.head[1], m.head[2], m.head[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("mouth_tendril", false)
    StageScene.SetPropTransform("mouth_tendril", m.head[1], m.head[2], m.head[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("p1c_figure_anim", false)
    StageScene.SetPropTransform("p1c_figure_anim", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    if ConceptLoop.child_head_loaded then
        StageScene.SetPropVisible("child_head", false)
        StageScene.SetPropAnimPlayback("child_head", false, 1.0, true)
    end
    if ConceptLoop.fig1c_loaded then
        for _, pn in ipairs({
            "fig1c_child", "fig1c_child_eyes", "fig1c_child_hair", "fig1c_adult", "fig1c_floor_centipede", "fig1c_bigcenti",
            "fig1c_centipede_01", "fig1c_centipede_02", "fig1c_centipede_03",
            "fig1c_centipede_04", "fig1c_centipede_05", "fig1c_centipede_06",
        }) do
            StageScene.SetPropVisible(pn, false)
        end
    end
    if ConceptLoop.child_body_loaded then
        StageScene.SetPropVisible("child_body", false)
    end
    if ConceptLoop.proof_head_before_loaded then
        StageScene.SetPropVisible("proof_head_before", false)
        StageScene.SetPropAnimPlayback("proof_head_before", false, 1.0, true)
    end
    if ConceptLoop.proof_body_before_loaded then
        StageScene.SetPropVisible("proof_body_before", false)
    end
    StageScene.SetPropVisible("wall_worms", false)
    StageScene.SetPropTransform("wall_worms", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("wall_swarms", false)
    StageScene.SetPropTransform("wall_swarms", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    hide_all_swarm()
    StageScene.SetPropVisible("toy_robot", true)
    StageScene.SetPropTransform("toy_robot", m.robot[1], m.robot[2], m.robot[3], 0.0, -14.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("purple_mist", true)
    StageScene.SetPropTransform("purple_mist", m.robot[1], 0.05, m.robot[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("kneeling_figure", false)
    StageScene.SetPropVisible("shadow_mass", false)
    if ConceptLoop.child_body_loaded then
        StageScene.SetPropVisible("child_body", false)
    end
    if ConceptLoop.shot1g_loaded then
        local sc = SHOT1G_CHILD_SCALE
        StageScene.SetPropVisible("child_kneel", true)
        StageScene.SetPropAnimPlayback("child_kneel", false, 1.0, false)
        StageScene.SetPropAnimFrame("child_kneel", 1650.0)
        StageScene.SetPropTransform("child_kneel", SHOT1G_ORIGIN[1], -SHOT1G_FLOOR_Y_LOCAL * sc, SHOT1G_ORIGIN[3], 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
        StageScene.SetPropVisible("slug", true)
        StageScene.SetPropAnimPlayback("slug", false, 1.0, false)
        StageScene.SetPropAnimFrame("slug", 1650.0)
        StageScene.SetPropTransform("slug", SHOT1G_ORIGIN[1], -SHOT1G_FLOOR_Y_LOCAL * sc, SHOT1G_ORIGIN[3], 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
    end
    StageScene.SetPropVisible("giant_hand", false)
    StageScene.SetPropVisible("giant_monster", false)
    hide_all_hsh()
    StageScene.SetPropVisible("basement_door", true)
    StageScene.SetPropTransform("basement_door", m.bdoor[1], m.bdoor[2], m.bdoor[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropTransform("exhaust_fan_0", -12.62, 2.48, 0.44, 0.0, 0.0, 22.0, 0.90, 0.90, 1.0)
    StageScene.SetPropTransform("exhaust_fan_1", -13.18, 2.48, 0.44, 0.0, 0.0, 58.0, 0.90, 0.90, 1.0)
    StageScene.SetPropTransform("exhaust_fan_2", -13.74, 2.48, 0.44, 0.0, 0.0, 12.0, 0.90, 0.90, 1.0)
end
local function ensure_child_head_loaded()
    if ConceptLoop.child_head_loaded then return true end
    if StageScene.LoadProp("child_head", "props/child_head/prop.json") then
        ConceptLoop.child_head_loaded = true
        return true
    end
    return false
end
local FIG1C_CENT_PROPS = {
    { name = "fig1c_bigcenti", manifest = "props/fig1c_m01/fig1c_bigcenti/prop.json", f0 = 845.0, f1 = 893.0 },
    { name = "fig1c_centipede_01", manifest = "props/fig1c_m01/fig1c_centipede_01/prop.json", f0 = 802.0, f1 = 878.0 },
    { name = "fig1c_centipede_02", manifest = "props/fig1c_m01/fig1c_centipede_02/prop.json", f0 = 873.0, f1 = 890.0 },
    { name = "fig1c_centipede_03", manifest = "props/fig1c_m01/fig1c_centipede_03/prop.json", f0 = 878.0, f1 = 930.0 },
    { name = "fig1c_centipede_04", manifest = "props/fig1c_m01/fig1c_centipede_04/prop.json", f0 = 886.0, f1 = 930.0 },
    { name = "fig1c_centipede_05", manifest = "props/fig1c_m01/fig1c_centipede_05/prop.json", f0 = 882.0, f1 = 930.0 },
    { name = "fig1c_centipede_06", manifest = "props/fig1c_m01/fig1c_centipede_06/prop.json", f0 = 876.0, f1 = 930.0 },
}
local function load_fig1c_world_poses()
    if ConceptLoop.fig1c_poses then return ConceptLoop.fig1c_poses end
    local poses = {}
    local energies = {}
    local balls = {}
    local raw = StageScene.ReadConceptFile(ConceptLoop.FIG1C_WORLD_POSES)
    if raw and #raw > 0 then
        local idx = 1
        while true do
            local s, e, fstr = raw:find('"(%d%d%d)"%s*:%s*{', idx)
            if not s then break end
            local fi = tonumber(fstr)
            local hs, he = raw:find('"child_head_bone"%s*:%s*%[', e)
            if hs and (hs - e) < 2500 then
                local nums = {}
                local pos = he + 1
                while #nums < 16 do
                    local ns, ne, nstr = raw:find("([%-%d%.eE%+]+)", pos)
                    if not ns then break end
                    nums[#nums + 1] = tonumber(nstr)
                    pos = ne + 1
                end
                if #nums == 16 and fi then
                    poses[fi] = nums
                end
                local bs, be = raw:find('"toy_ball"%s*:%s*{%s*"active"%s*:%s*true%s*,%s*"world"%s*:%s*%[', pos)
                if bs and (bs - pos) < 3500 and fi then
                    local bnums = {}
                    local bpos = be + 1
                    while #bnums < 16 do
                        local ns, ne, nstr = raw:find("([%-%d%.eE%+]+)", bpos)
                        if not ns then break end
                        bnums[#bnums + 1] = tonumber(nstr)
                        bpos = ne + 1
                    end
                    if #bnums == 16 then
                        balls[fi] = { bnums[4], bnums[8], bnums[12] }
                    end
                end
                local ks, ke, kstr = raw:find('"key_light_energy_W"%s*:%s*([%-%d%.eE%+]+)', pos)
                if ks and (ks - pos) < 5500 and fi then
                    energies[fi] = tonumber(kstr)
                end
                idx = pos
            else
                idx = e + 1
            end
        end
    end
    ConceptLoop.fig1c_poses = poses
    ConceptLoop.fig1c_key_energies = energies
    ConceptLoop.fig1c_ball_poses = balls
    local count, bcount = 0, 0
    for _ in pairs(poses) do count = count + 1 end
    for _ in pairs(balls) do bcount = bcount + 1 end
    Fox.Log(string.format("P1C_EVENT:fig1c_world_poses_loaded frames=%d balls=%d", count, bcount))
    return poses
end
local function load_shot1c_door_angles()
    if ConceptLoop.shot1c_door_angles then return ConceptLoop.shot1c_door_angles end
    local angles = {}
    local raw = StageScene.ReadConceptFile(ConceptLoop.FIG1C_DOOR_PATH)
    if raw and #raw > 0 then
        local fsec = raw:find('"frames"%s*:%s*{')
        if fsec then
            local idx = fsec
            while true do
                local s, e, fstr = raw:find('"(%d%d%d)"%s*:%s*{', idx)
                if not s then break end
                local fi = tonumber(fstr)
                local ds, de, dstr = raw:find('"door_open_deg"%s*:%s*([%-%d%.eE%+]+)', e)
                if ds and (ds - e) < 1200 and fi then
                    angles[fi] = tonumber(dstr)
                    idx = de + 1
                else
                    idx = e + 1
                end
            end
        end
    end
    ConceptLoop.shot1c_door_angles = angles
    local count = 0
    for _ in pairs(angles) do count = count + 1 end
    Fox.Log(string.format("P1C_EVENT:shot1c_door_angles_loaded frames=%d", count))
    return angles
end
local function sample_shot1c_door_angle(fi_float, fallback)
    local f0 = clamp(math.floor(fi_float), 777, 939)
    local f1 = clamp(f0 + 1, 777, 939)
    if StageScene.SampleShot1cDoorAngle then
        local a0 = StageScene.SampleShot1cDoorAngle(f0)
        if a0 ~= nil then
            local a1 = StageScene.SampleShot1cDoorAngle(f1) or a0
            return lerp(a0, a1, clamp(fi_float - f0, 0.0, 1.0))
        end
    end
    local angles = load_shot1c_door_angles()
    local a0 = angles[f0]
    if a0 == nil then return fallback end
    local a1 = angles[f1]
    if a1 == nil then return a0 end
    return lerp(a0, a1, clamp(fi_float - f0, 0.0, 1.0))
end
local function sample_fig1c_key_energy(fi_float)
    local f0 = clamp(math.floor(fi_float), 802, 930)
    local f1 = clamp(f0 + 1, 802, 930)
    if StageScene.SampleFig1cKeyEnergy then
        local e0 = StageScene.SampleFig1cKeyEnergy(f0)
        if e0 ~= nil then
            local e1 = StageScene.SampleFig1cKeyEnergy(f1) or e0
            return lerp(e0, e1, clamp(fi_float - f0, 0.0, 1.0))
        end
    end
    load_fig1c_world_poses()
    local energies = ConceptLoop.fig1c_key_energies or {}
    local e0 = energies[f0] or 400.0
    local e1 = energies[f1] or e0
    return lerp(e0, e1, clamp(fi_float - f0, 0.0, 1.0))
end
local function hide_fig1c_props()
    if not ConceptLoop.fig1c_loaded then return end
    StageScene.SetPropVisible("fig1c_child", false)
    StageScene.SetPropVisible("fig1c_child_eyes", false)
    StageScene.SetPropVisible("fig1c_child_hair", false)
    StageScene.SetPropVisible("fig1c_adult", false)
    for _, c in ipairs(FIG1C_CENT_PROPS) do
        StageScene.SetPropVisible(c.name, false)
    end
end
local function ensure_fig1c_loaded()
    if ConceptLoop.fig1c_loaded then return true end
    local ok_c = StageScene.LoadProp("fig1c_child", ConceptLoop.FIG1C_CHILD_PROP)
    local ok_a = StageScene.LoadProp("fig1c_adult", ConceptLoop.FIG1C_ADULT_PROP)
    if not (ok_c and ok_a) then
        Fox.Log(string.format("P1C_EVENT:fig1c_load_failed child=%s adult=%s", tostring(ok_c), tostring(ok_a)))
        return false
    end
    StageScene.SetPropAnimPlayback("fig1c_child", false, 1.0, false)
    StageScene.LoadProp("fig1c_child_eyes", "props/fig1c_m01/fig1c_child_eyes/prop.json")
    StageScene.SetPropAnimPlayback("fig1c_child_eyes", false, 1.0, false)
    ConceptLoop.fig1c_hair_ok = StageScene.LoadProp("fig1c_child_hair", "props/fig1c_m01/fig1c_child_hair/prop.json")
    if ConceptLoop.fig1c_hair_ok then
        StageScene.SetPropAnimPlayback("fig1c_child_hair", false, 1.0, false)
        StageScene.SetPropVisible("fig1c_child_hair", false)
    end
    if StageScene.LoadProp("fig1c_floor_centipede", "props/centipede/prop_v11.json") then
        StageScene.SetPropAnimPlayback("fig1c_floor_centipede", false, 1.0, false)
        StageScene.SetPropVisible("fig1c_floor_centipede", false)
    end
    StageScene.SetPropAnimPlayback("fig1c_adult", false, 1.0, false)
    for _, c in ipairs(FIG1C_CENT_PROPS) do
        StageScene.LoadProp(c.name, c.manifest)
        StageScene.SetPropAnimPlayback(c.name, false, 1.0, false)
        StageScene.SetPropVisible(c.name, false)
    end
    if not StageScene.SampleFig1cPose then
        load_fig1c_world_poses()
    end
    if not StageScene.SampleShot1cDoorAngle then
        load_shot1c_door_angles()
    end
    ConceptLoop.fig1c_loaded = true
    Fox.Log("P1C_EVENT:fig1c_loaded")
    return true
end
local function sample_head_bone_bl(fi_float)
    local f0 = clamp(math.floor(fi_float), 802, 930)
    local f1 = clamp(f0 + 1, 802, 930)
    local u = clamp(fi_float - f0, 0.0, 1.0)
    local m0, m1
    if StageScene.SampleFig1cPose then
        m0 = StageScene.SampleFig1cPose(f0)
        if m0 then
            m1 = StageScene.SampleFig1cPose(f1) or m0
        end
    end
    if not m0 then
        local poses = load_fig1c_world_poses()
        m0 = poses[f0] or poses[861]
        m1 = poses[f1] or m0
    end
    if not m0 then return nil end
    local m = {}
    for i = 1, 16 do
        m[i] = lerp(m0[i], m1[i], u)
    end
    return m
end
local function fig1c_bl_to_game_point(x, y, z)
    local o = ConceptLoop.FIG1C_ORIGIN
    local th = math.rad(ConceptLoop.FIG1C_YAW_DEG)
    local c, s = math.cos(th), math.sin(th)
    local gx = o[1] + x * c - y * s
    local gy = o[2] + z
    local gz = o[3] - x * s - y * c
    return gx, gy, gz
end
local function sample_fig1c_ball_pos(fi_float)
    local f0 = clamp(math.floor(fi_float), 740, 801)
    local f1 = clamp(f0 + 1, 740, 801)
    local u = clamp(fi_float - f0, 0.0, 1.0)
    local b0x, b0y, b1x, b1y
    if StageScene.SampleFig1cBall then
        local x0, y0 = StageScene.SampleFig1cBall(f0)
        if x0 ~= nil then
            local x1, y1 = StageScene.SampleFig1cBall(f1)
            b0x, b0y = x0, y0
            b1x, b1y = x1 or x0, y1 or y0
        end
    end
    if b0x == nil then
        load_fig1c_world_poses()
        local balls = ConceptLoop.fig1c_ball_poses or {}
        local b0 = balls[f0] or balls[777] or { -0.02, -0.07, 0.123 }
        local b1 = balls[f1] or b0
        b0x, b0y, b1x, b1y = b0[1], b0[2], b1[1], b1[2]
    end
    local bx = lerp(b0x, b1x, u)
    local by = lerp(b0y, b1y, u)
    local gx, _, gz = fig1c_bl_to_game_point(bx, by, 0.095)
    return gx - 0.12, 0.095, gz + 0.08
end
local function mat4_mul(a, b)
    local out = {}
    for r = 0, 3 do
        for c = 0, 3 do
            out[r * 4 + c + 1] = a[r * 4 + 1] * b[c + 1]
                               + a[r * 4 + 2] * b[4 + c + 1]
                               + a[r * 4 + 3] * b[8 + c + 1]
                               + a[r * 4 + 4] * b[12 + c + 1]
        end
    end
    return out
end
local function mat4_tr(tx, ty, tz)
    return {
        1, 0, 0, tx,
        0, 1, 0, ty,
        0, 0, 1, tz,
        0, 0, 0,  1,
    }
end
local function mat4_rx(deg)
    local r = math.rad(deg)
    local c, s = math.cos(r), math.sin(r)
    return {
        1, 0,  0, 0,
        0, c, -s, 0,
        0, s,  c, 0,
        0, 0,  0, 1,
    }
end
local function mat4_ry(deg)
    local r = math.rad(deg)
    local c, s = math.cos(r), math.sin(r)
    return {
         c, 0, s, 0,
         0, 1, 0, 0,
        -s, 0, c, 0,
         0, 0, 0, 1,
    }
end
local function mat4_rz(deg)
    local r = math.rad(deg)
    local c, s = math.cos(r), math.sin(r)
    return {
        c, -s, 0, 0,
        s,  c, 0, 0,
        0,  0, 1, 0,
        0,  0, 0, 1,
    }
end
local function set_prop_mat4(name, m)
    StageScene.SetPropMatrix(name,
        m[1],  m[2],  m[3],  m[4],
        m[5],  m[6],  m[7],  m[8],
        m[9],  m[10], m[11], m[12],
        m[13], m[14], m[15], m[16])
end
local M_FILL_SH = 0.25
local M_WALL = { {898.0, 0.0}, {904.0, 3500.0}, {912.0, 11000.0}, {925.0, 3200.0}, {930.0, 9000.0}, {939.0, 9000.0} }
local M_JAMB = { {802.0, 0.0}, {804.0, 500.0}, {861.0, 600.0}, {870.0, 480.0}, {878.0, 250.0}, {885.0, 300.0}, {889.0, 1200.0}, {892.0, 3000.0}, {894.0, 1200.0}, {896.0, 300.0}, {904.0, 60.0}, {912.0, 380.0}, {925.0, 250.0}, {939.0, 250.0} }
local M_SOFT = { {856.0, 1.0}, {861.0, 1.28}, {870.0, 2.15}, {878.0, 1.03}, {884.0, 0.58}, {888.0, 1.12}, {892.0, 1.25}, {900.0, 1.0} }
local M_HEAD_EV = { {850.0, 0.0}, {861.0, 0.25}, {870.0, 0.35}, {878.0, 0.35}, {881.0, -0.40}, {884.0, -1.80}, {888.0, 0.25}, {892.0, -0.80}, {896.0, 0.20}, {904.0, 0.20}, {912.0, 0.15}, {920.0, 0.0} }
local M_SP = { d = 0.5, c = 100.0, i = 62.0, r = 2.0, lm = 1.0 }
local M_FLF = 1.6
local M_FLK = 2.0
local M_K = { dx = -0.55, y = 1.25, dz = -0.45, lm = 0.62, fill = 0.10, floor = 1.5, cone = 38, inner = 20, rng = 1.18, sat = 0.78, lift = 0.9, liftk = 1.8, tint = 1.0, soft = 2.0, jrng = 1.9, deblue = 1.0, d2 = 0.5, h2 = 0.0, r2 = 3.0, c2 = 90, i2 = 60, lm2 = 0.6, flate = 60, door1 = -5.0, door2 = 0.0, c3 = 40, i3 = 22, f2 = 1.0 }
M_K.BIG_K = { {845, 1.0}, {893, 1.0} }
M_K.WORM_K = { {802, 0.8}, {884, 0.8}, {889, 0.55}, {893, 0.45}, {914, 0.4}, {930, 0.4} }
local M_BACK_X, M_BACK_Y, M_BACK_GAIN = 0.0, 0.0, 0.0
local function update_fig1c_centipedes(fi_float, ox_use, oy_use, oz_use, yaw_use, group_mat)
    if fi_float >= 870.0 and fi_float <= 879.5 then
        local fx = sample_curve({{870,2.096},{872,2.073},{874,2.068},{879.5,2.058}}, fi_float)
        local fz = sample_curve({{870,6.242},{872,6.247},{874,6.231},{876,6.242},{879.5,6.247}}, fi_float)
        local fyaw = sample_curve({{870,71},{872.5,90},{879.5,96}}, fi_float)
        StageScene.SetPropTransform("fig1c_floor_centipede", fx, 0.0008, fz, 0.0, fyaw, 0.0, 0.85, 0.95, 0.95)
        StageScene.SetPropAnimFrame("fig1c_floor_centipede", ((fi_float - 867.0) * 2.0) % 24.0)
        StageScene.SetPropTint("fig1c_floor_centipede", 4.2, 3.1, 2.9, 1.0)
        StageScene.SetPropVisible("fig1c_floor_centipede", true)
    else
        StageScene.SetPropVisible("fig1c_floor_centipede", false)
    end
    for _, c in ipairs(FIG1C_CENT_PROPS) do
        local parked = c.name == "fig1c_bigcenti" and fi_float >= 870.0 and fi_float < 872.0
        if not parked and fi_float >= c.f0 and fi_float <= c.f1
            and (c.name ~= "fig1c_centipede_01" or fi_float > 835.0) then
            if group_mat then
                set_prop_mat4(c.name, group_mat)
            else
                StageScene.SetPropTransform(c.name, ox_use, oy_use, oz_use, 0.0, yaw_use, 0.0, 1.0, 1.0, 1.0)
            end
            StageScene.SetPropAnimFrame(c.name, clamp(fi_float, c.f0, c.f1))
            local k = sample_curve(c.name == "fig1c_bigcenti" and M_K.BIG_K or M_K.WORM_K, fi_float)
            StageScene.SetPropTint(c.name, k, k, k, 1.0)
            StageScene.SetPropVisible(c.name, true)
        else
            StageScene.SetPropVisible(c.name, false)
        end
    end
end
function ConceptLoop.SetChildHeadEnabled(enabled)
    ConceptLoop.child_head_enabled = enabled and true or false
    StageScene.SetConceptFlag("child_head", ConceptLoop.child_head_enabled)
    if ConceptLoop.child_head_enabled then
        ensure_fig1c_loaded()
    else
        hide_fig1c_props()
        if ConceptLoop.child_head_loaded then
            StageScene.SetPropVisible("child_head", false)
            StageScene.SetPropAnimPlayback("child_head", false, 1.0, true)
        end
    end
end
local function place_child_head_in_gap(anim_frame, auto_play)
    if not ensure_child_head_loaded() then return false end
    local p = ConceptLoop.child_head_pos
    local r = ConceptLoop.child_head_rot
    local s = ConceptLoop.child_head_scale
    StageScene.SetPropTransform("child_head", p[1], p[2], p[3], r[1], r[2], r[3], s[1], s[2], s[3])
    StageScene.SetPropVisible("child_head", true)
    if anim_frame ~= nil then
        StageScene.SetPropAnimFrame("child_head", anim_frame)
    end
    if auto_play ~= nil then
        StageScene.SetPropAnimPlayback("child_head", auto_play, 1.0, true)
    end
    return true
end
local function ensure_shot1g_props_loaded()
    if ConceptLoop.shot1g_loaded then return true end
    local ok_c = StageScene.LoadProp("child_kneel", "props/child_kneel/prop.json")
    local ok_s = StageScene.LoadProp("slug", "props/slug/prop.json")
    if ok_c and ok_s then
        ConceptLoop.shot1g_loaded = true
        StageScene.SetPropVisible("kneeling_figure", false)
        StageScene.SetPropVisible("shadow_mass", false)
        if ConceptLoop.child_body_loaded then
            StageScene.SetPropVisible("child_body", false)
        end
        local sc = SHOT1G_CHILD_SCALE
        StageScene.SetPropAnimPlayback("child_kneel", false, 1.0, false)
        StageScene.SetPropAnimFrame("child_kneel", 1650.0)
        StageScene.SetPropTransform("child_kneel", SHOT1G_ORIGIN[1], -SHOT1G_FLOOR_Y_LOCAL * sc, SHOT1G_ORIGIN[3], 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
        StageScene.SetPropAnimPlayback("slug", false, 1.0, false)
        StageScene.SetPropAnimFrame("slug", 1650.0)
        StageScene.SetPropTransform("slug", SHOT1G_ORIGIN[1], -SHOT1G_FLOOR_Y_LOCAL * sc, SHOT1G_ORIGIN[3], 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
        StageScene.SetPropVisible("child_kneel", true)
        StageScene.SetPropVisible("slug", true)
        Fox.Log("S1G_EVENT:props_loaded")
        return true
    end
    return false
end
Clockwork.flash = {
    {1792, 0}, {1794, 0.54}, {1796.6, 0.95}, {1798.4, 0.24},
    {1800.2, 0.67}, {1802.4, 0.065}, {1804.5, 0.075}, {1806.3, 1},
    {1807.6, 0.79}, {1809.2, 0.21}, {1811.2, 0.89}, {1813, 0.40}, {1815, 0},
}
local function shot1g_flash_intensity(fi)
    if fi < 1793.0 or fi > 1814.5 then return 0.0 end
    if fi <= 1797.0 then
        return lerp(0.35, 0.98, (fi - 1793.0) / 4.0)
    elseif fi < 1798.5 then
        return 0.06
    elseif fi <= 1801.0 then
        local d = math.abs(fi - 1800.0)
        return clamp(0.68 - 0.28 * d, 0.22, 0.68)
    elseif fi < 1805.2 then
        return 0.04
    elseif fi <= 1808.2 then
        local d = math.abs(fi - 1806.0)
        return clamp(1.05 - 0.16 * d, 0.65, 1.05)
    elseif fi < 1809.6 then
        return 0.06
    else
        local u = clamp((fi - 1810.0) / 4.5, 0.0, 1.0)
        if fi < 1811.0 then
            return lerp(0.55, 0.82, clamp(fi - 1810.0, 0.0, 1.0))
        end
        return lerp(0.82, 0.0, smoothstep((fi - 1811.0) / 3.2))
    end
end
local function apply_shot1g_frame(fi, apply_grade)
    ensure_shot1g_props_loaded()
    StageScene.SetPropVisible("kneeling_figure", false)
    StageScene.SetPropVisible("shadow_mass", false)
    if ConceptLoop.child_body_loaded then
        StageScene.SetPropVisible("child_body", false)
    end
    local ox, oz = SHOT1G_ORIGIN[1], SHOT1G_ORIGIN[3]
    local y0 = SHOT1G_FLOOR_Y_LOCAL
    local sc = SHOT1G_CHILD_SCALE
    local fi_clamped = clamp(fi, 1650.0, 1873.0)
    StageScene.SetPropVisible("child_kneel", true)
    StageScene.SetPropTransform("child_kneel", ox, SHOT1G_ORIGIN[2], oz, 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
    StageScene.SetPropAnimFrame("child_kneel", fi_clamped)
    local slug_vis = (fi < 1824.0)
    StageScene.SetPropVisible("slug", slug_vis)
    if slug_vis then
        StageScene.SetPropTransform("slug", ox, -y0 * sc + SHOT1G_SLUG_LIFT, oz, 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
        StageScene.SetPropAnimFrame("slug", fi_clamped)
    end
    do
        local lit = ConceptLoop.forced_hold and 0 or clamp(sample_curve(Clockwork.flash, fi), 0, 1)
        local dim = lerp(1.0, SHOT1G_POST_DIM, smoothstep((fi - 1813.0) / 6.0)) * lerp(1.0, 0.40, smoothstep(lit / 0.5))
        StageScene.SetPropTint("child_kneel", dim * lerp(0.86, 1.0, lit), dim * lerp(1.0, 0.95, lit), dim * lerp(0.94, 0.90, lit), 1.0)
    end
    local fl
    if ConceptLoop.forced_hold then
        fl = shot1g_flash_intensity(fi)
    elseif StageScene.ReducedFlashing() then
        fl = 0.23 * smoothstep((fi - 1791) / 9) * (1 - smoothstep((fi - 1807) / 10))
    else
        fl = sample_curve(Clockwork.flash, fi)
    end
    local fl_c = clamp(fl, 0.0, 1.0)
    local post_collapse = smoothstep((fi - 1814.0) / 5.0)
    apply_toy_shot_lighting({ S04_1G = true, S03_1F = true })
    if ConceptLoop.forced_hold then Clockwork.tick((fi - 1600.0) / SHOT1G_FPS, false, false) end
    local mist_a = lerp(lerp(0.46, 0.20, post_collapse), 0.08, fl_c)
    Clockwork.air = lerp(lerp(1.0, 0.48, ConceptLoop.toy_reveal or 0.0) * (1 - 0.35 * post_collapse), 0.20, fl_c)
    StageScene.SetPropTint("toy_set_haze_purple", 0.62, 0.62, 1.75, mist_a * 0.75 * (Clockwork.power or 1))
    local playing = apply_grade and not ConceptLoop.forced_hold
    local shadow = playing and smoothstep((fi - 1862) / 11) or 0
    StageScene.SetLightPos("Light_Corridor_1G_LeftWallFill", ox + 0.59, 1.71, oz - 0.22)
    StageScene.SetLightAim("Light_Corridor_1G_LeftWallFill", -0.30, -0.42, 0.86, 158.0, 16.0, 5.2)
    local wall = playing and (151.0 + 35.0 * fl_c) or lerp(lerp(240.0, 185.0, post_collapse), 290.0, fl_c)
    Clockwork.light("Light_Corridor_1G_LeftWallFill", true, lerp(wall, 133, shadow),
                        lerp(playing and 0.52 or 0.54, 0.72, fl_c), lerp(playing and 0.69 or 0.68, 0.84, fl_c), 0.94)
    StageScene.SetLightPos("Light_Corridor_1G_FloorAmbient", ox + 0.85, 1.57, oz + 0.26)
    StageScene.SetLightAim("Light_Corridor_1G_FloorAmbient", -0.62, -0.79, playing and 0.06 or -0.21, playing and 84.0 or 98.0, playing and 20.0 or 49.0, 3.65)
    Clockwork.light("Light_Corridor_1G_FloorAmbient", true, lerp(lerp(165.0, 173.0, post_collapse), 372.0, fl_c) * (1 - shadow),
                        lerp(0.56, 0.98, fl_c), lerp(0.66, 0.92, fl_c), lerp(0.92, 0.85, fl_c))
    local olive_on = (fi < 1824.0)
    local olive_lum = olive_on and lerp(ConceptLoop.forced_hold and 36 or 48, playing and 3 or 9, fl_c) * (1 - smoothstep((fi - 1810) / 14)) or 0
    StageScene.SetLightPos("L_1g_slug_olive", ox + 0.24, 1.50, oz - 0.22)
    StageScene.SetLightAim("L_1g_slug_olive", 0.0, -1.0, 0.0, 0.0, 0.0, 0.66)
    Clockwork.light("L_1g_slug_olive", olive_on, olive_lum, 0.31, 0.57, 0.22)
    StageScene.SetLightPos("L_1g_flash", ox + 1.62, 1.86, oz + 0.10)
    StageScene.SetLightAim("L_1g_flash", -0.94, -0.08, -0.29, 33.0, 12.0, 3.10)
    if playing then
        StageScene.SetLightScales("Light_Corridor_FarGloom", 0.0, 1.0)
        StageScene.SetLightPos("Light_Corridor_FarGloom", -0.80, 1.60, 16.35)
        StageScene.SetLightAim("Light_Corridor_FarGloom", -0.20, -0.95, 0.05, 98, 36, 3.4)
        local _, _, pz = StageScene.GetPlayerPos()
        local lit = 18 + 150 * smoothstep((pz - 13.3) / 1.1) + 40 * (ConceptLoop.toy_reveal or 0)
        Clockwork.light("Light_Corridor_FarGloom", true, lerp(lit, 40, fl_c), 0.27, 0.34, 1.0)
        local turn = ConceptLoop.toy_reveal or 0
        StageScene.SetLightScales("Light_Corridor_1E_CornerSpill", 0.07, 1)
        StageScene.SetLightPos("Light_Corridor_1E_CornerSpill", 0.24, 1.97, 14.35)
        StageScene.SetLightAim("Light_Corridor_1E_CornerSpill", unpack(Clockwork.CORNER))
        Clockwork.light("Light_Corridor_1E_CornerSpill", true, lerp(Clockwork.SPILL, 85, turn) * (1 - shadow), 0.52, 0.65, 0.88)
        StageScene.SetLightPos("Light_Corridor_1F_CoolBounce", -1.46, 1.29, 16.18)
        StageScene.SetLightAim("Light_Corridor_1F_CoolBounce", -0.32, -0.48, 0.89, 108, 54, 2.8)
        StageScene.SetLightScales("Light_Corridor_1F_CoolBounce", 0.17, 1)
        StageScene.SetPropTint("pt_toy_door_leaf", 0.82, 0.80, 0.57, 1)
        StageScene.SetPropTint("pt_toy_door_frame", 0.55, 0.53, 0.43, 1)
        Clockwork.light("Light_Corridor_1F_CoolBounce", true, lerp(47, 92, turn) * (1 - shadow), 0.73, 0.83, 0.71)
        StageScene.SetLightPos("Light_1G_WarmFlash_Spot", ox + 1.70, 2.80, oz + 0.10)
        StageScene.SetLightAim("Light_1G_WarmFlash_Spot", -1.42, -1.95, 0.02, 41.0, 3.0, 5.60)
        StageScene.SetLightScales("Light_1G_WarmFlash_Spot", 0.68, 1)
        Clockwork.light("Light_1G_WarmFlash_Spot", fl > 0.01, fl * 1450.0, 1.00, 0.87, 0.64)
        StageScene.SetLightPos("L_1g_flash", ox + 1.30, 1.95, 15.70)
        StageScene.SetLightAim("L_1g_flash", -1.30, -0.02, 0.44, 46.0, 3.0, 3.10)
        Clockwork.light("L_1g_flash", olive_on and fl > 0.01, fl * 420.0, 1.00, 0.84, 0.64)
    else
        StageScene.SetLightPos("Light_1G_WarmFlash_Spot", ox + 0.35, 2.78, oz + 0.14)
        StageScene.SetLightAim("Light_1G_WarmFlash_Spot", -0.10, -0.97, -0.04, 51.0, 32.0, 5.4)
        Clockwork.light("Light_1G_WarmFlash_Spot", fl > 0.01, fl * 990.0, 1.00, 0.88, 0.71)
        Clockwork.light("L_1g_flash", olive_on and fl > 0.01, fl * 186.0, 1.00, 0.85, 0.69)
    end
    StageScene.SetBloom(lerp(1.77, 1.32, fl_c), lerp(0.55, 0.68, fl_c), lerp(2.85, 2.15, fl_c))
    Clockwork.light("Light_Toy_1G_Blue",   true, lerp(112.0, 71.0, fl_c), 0.30, 0.69, 1.00)
    Clockwork.light("Light_Toy_1G_Orange", true, lerp(145.0, 81.0, fl_c), 1.00, 0.34, 0.09)
    Clockwork.light("Light_Toy_1G_Robot2", true, lerp(83.0, playing and 26.0 or 58.0, fl_c), 0.60, 0.34, 1.00)
    Clockwork.light("Light_Toy_1G_Violet", true, lerp(83.0, playing and 20.0 or 47.0, fl_c), 0.80, 0.26, 1.00)
    StageScene.SetLightAim("Light_Toy_1G_UFO2", 0.0, -1.0, 0.0, 0.0, 0.0, 0.49)
    Clockwork.light("Light_Toy_1G_UFO2", true, lerp(94.0, 76.0, fl_c), 0.51, 1.00, 0.55)
    if apply_grade then
        local ev_1g = lerp(0.29, 0.15, fl_c)
        if playing then
            local entry = ConceptLoop.phase == "corridor" and 1 or 1 - smoothstep(ConceptLoop.phase_t / 1.25)
            local turn = ConceptLoop.toy_reveal or 0
            ev_1g = lerp(ev_1g - 0.46 * entry + lerp(0.26 + 0.09 * turn, 1.11, fl_c), 0.24, shadow)
        end
        StageScene.SetAtmosphere(
            lerp(FOG_SEG2.dens, 0.036, fl_c),
            lerp(FOG_SEG2.r, playing and 0.44 or 0.46, fl_c), lerp(FOG_SEG2.g, playing and 0.43 or 0.38, fl_c), lerp(FOG_SEG2.b, playing and 0.42 or 0.62, fl_c),
            lerp(FOG_SEG2.near, 1.8, fl_c), FOG_SEG2.far,
            lerp(0.0024, 0.0032, fl_c), lerp(0.0018, playing and 0.0030 or 0.0024, fl_c), lerp(0.0052, playing and 0.0036 or 0.0064, fl_c)
        )
        apply_look(LOOK_SEG2, false)
        local soft_1g = sample_curve({
            {1650.0, 0.56}, {1700.0, 0.56}, {1760.0, 0.44}, {1797.0, 0.36}, {1824.0, 0.48}, {1860.0, 0.52},
        }, fi)
        StageScene.SetLens(LOOK_SEG2.ca, LOOK_SEG2.vig, soft_1g)
        StageScene.SetFilmicGrade(
            lerp(LOOK_SEG2.sat, 0.90, fl_c), lerp(LOOK_SEG2.con, 1.00, fl_c), LOOK_SEG2.roll, lerp(LOOK_SEG2.gamma, 0.94, fl_c),
            lerp(LOOK_SEG2.sr, 0.92, fl_c), lerp(LOOK_SEG2.sg, playing and 0.97 or 0.94, fl_c), lerp(LOOK_SEG2.sb, playing and 0.94 or 1.06, fl_c),
            lerp(LOOK_SEG2.hr, 1.01, fl_c), lerp(LOOK_SEG2.hg, 0.99, fl_c), lerp(LOOK_SEG2.hb, 0.96, fl_c),
            LOOK_SEG2.lr + (playing and 0.014 or 0.0),
            LOOK_SEG2.lg + (playing and 0.019 or 0.0),
            LOOK_SEG2.lb + (playing and 0.024 or 0.0)
        )
        StageScene.SetHaze(lerp(lerp(0.060, 0.032, playing and (ConceptLoop.toy_reveal or 0) or 0), playing and 0.050 or 0.074, fl_c), 0.50, 2.40, 12.0, 0.0,
                           lerp(0.84, 0.96, fl_c), lerp(0.72, playing and 0.88 or 0.80, fl_c), lerp(1.22, playing and 0.94 or 1.14, fl_c))
        StageScene.SetGiBoost(lerp(0.68, 0.34, fl_c))
        local settle = playing and (ConceptLoop.toy_reveal or 0.0) or 1.0
        local mist = lerp(playing and 0.90 or 1.29, playing and 0.40 or 0.81, settle) * (1 - shadow)
        StageScene.SetVolSmoke(lerp(mist, playing and 0.06 or 0.61, fl_c) * (Clockwork.power or 1), lerp(-2.48, -2.55, settle), lerp(0.393, 0.179, settle), 16.78,
                               lerp(0.965, 2.62, settle), lerp(0.665, 0.439, settle), lerp(0.885, 1.39, settle),
                               lerp(0.61, 1.82, settle), -0.02, playing and 0.62 or 0.75, playing and 0.62 or 0.72, 1.13,
                               lerp(0.014, playing and 0.040 or 0.084, settle), lerp(9.80, 3.97, settle), 5.40, ConceptLoop.time * 0.34)
        StageScene.SetGrade(0.98, 0.99, 1.01, ev_1g, 0.56, 0.90, 0.014, 0.016, 0.026, 0.82, true)
    end
end
local function ensure_child_body_loaded()
    if ConceptLoop.child_body_loaded then return true end
    if StageScene.LoadProp("child_body", "props/child_body/prop.json") then
        ConceptLoop.child_body_loaded = true
        return true
    end
    return false
end
function ConceptLoop.SetChildBodyEnabled(enabled)
    ConceptLoop.child_body_enabled = enabled and true or false
    StageScene.SetConceptFlag("child_body", ConceptLoop.child_body_enabled)
    if ConceptLoop.child_body_enabled then
        if ensure_child_body_loaded() then
            local m = ConceptLoop.markers
            if m and m.kneel then
                StageScene.SetPropVisible("kneeling_figure", false)
                StageScene.SetPropTransform("child_body", m.kneel[1], m.kneel[2], m.kneel[3], 0.0, -90.0, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropVisible("child_body", true)
            end
        end
    elseif ConceptLoop.child_body_loaded then
        StageScene.SetPropVisible("child_body", false)
        StageScene.SetPropVisible("kneeling_figure", true)
    end
end
local function disable_all_lights()
    local names = {
        "Light_Window1_DaylightKey", "Light_Window1_SkyBounce", "Light_Window1_FloorBounce",
        "Light_Corridor_MidFill", "Light_Corridor_FarGloom", "Light_Door2_InteriorWarm",
        "L_window_sky", "L_window_reveal", "L_sill_bounce", "L_window_sun", "L_left_wall_sun",
        "L_window_bounce", "L_right_near_fill", "L_floor_sheen", "L_right_wall_fill", "L_seg1_ambient",
        "L_door2_room", "L_door2_daylight", "L_door2_p1c_fill", "L_door2_front", "L_seg1_bulb", "L_door2_slant", "L_door2_reveal",
        "L_toy_robot", "L_toy_cyan", "L_toy_orange", "L_kneeling_rim",
        "L_1g_flash", "L_1g_slug_olive", "L_1g_toy_purple", "L_1g_toy_green", "L_ambush_flash",
        "L_seg3_bulb1", "L_seg3_bulb2", "L_exhaust_fans", "L_exhaust_fan_L", "L_exhaust_fan_R",
        "L_stairs_bulb", "L_stairs_mid",
    }
    for _, ln in ipairs(names) do
        StageScene.SetLight(ln, false, 0.0, 1.0, 1.0, 1.0)
    end
    StageScene.SetPropVisible("set_1e_lamp_glow", false)
    StageScene.SetPropVisible("set_1e_lamp_halo", false)
    disable_toy_set_lights()
end
function Clockwork.hall_surface(shade)
    StageScene.SetPropTint("set_1e_static", shade, shade, shade, 1.0)
    StageScene.SetPropTint("pt_door3_frame", 0.95 * shade, 0.92 * shade, 0.86 * shade, 1.0)
    StageScene.SetPropTint("pt_door3_leaf", 1.5 * shade, 1.46 * shade, 1.34 * shade, 1.0)
    StageScene.SetPropTint("set_1e_extinguisher", 1.9 * shade, 1.5 * shade, 1.4 * shade, 1.0)
    StageScene.SetPropTint("set_1e_welcome_letters", 0.72 * shade, 0.76 * shade, 0.74 * shade, 1.0)
    StageScene.SetPropTint("set_1e_floor_papers", shade, shade, shade, 1.0)
end
function Clockwork.prepare()
    StageScene.SetPropVisible("open_set_far_wall", false)
    StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
    StageScene.SetCollisionOwnerActive("COL_SchoolThreshold", true)
    Clockwork.hall_surface(0.146)
    Clockwork.set_power(0)
    ConceptLoop.arch_drawn = false
    ConceptLoop.toy_frame = nil
    ConceptLoop.hall_beat = nil
    ConceptLoop.key_z = nil
    ConceptLoop.last_beat = nil
    ConceptLoop.hall_key = nil
    ConceptLoop.hall_lamp = nil
    ConceptLoop.return_level = 0
    ConceptLoop.swarm_start = nil
    Clockwork.visible(false)
    StageScene.SetPropVisible("toy_set_static", true)
    StageScene.SetPropVisible("pt_toy_door_frame", true)
    StageScene.SetPropVisible("pt_toy_door_leaf", true)
    StageScene.SetPropTint("pt_toy_door_frame", 0.43, 0.43, 0.43, 1)
    StageScene.SetPropTint("pt_toy_door_leaf", 0.43, 0.43, 0.43, 1)
    StageScene.SetPropVisible("toy_set_glow_static", false)
    StageScene.SetPropVisible("toy_set_glow_1f1g", false)
    StageScene.SetPropVisible("toy_set_haze_purple", false)
    StageScene.SetPropTint("toy_set_glow_static", 1, 1, 1, 0)
    Clockwork.tick(0, false, false)
end
Clockwork.KEY = {
    1158, 0.02, 1159, 0.25, 1160, 0.52, 1161, 0.64, 1163, 0.53, 1166, 0.30, 1169, 0.155, 1172, 0.066, 1176, 0.015,
    1181, 0.0, 1183, 0.10, 1185, 0.42, 1187, 0.60, 1190, 0.49, 1193, 0.29, 1197, 0.128, 1199, 0.24, 1201, 0.425,
    1204, 0.37, 1208, 0.262, 1211, 0.33, 1214, 0.28, 1217, 0.20, 1220, 0.108, 1225, 0.056, 1229, 0.036, 1234, 0.012,
    1240, 0.0, 1284, 0.0, 1286, 0.80, 1289, 0.60, 1293, 0.44, 1296, 0.28, 1299, 0.176, 1304, 0.106, 1308, 0.05,
    1312, 0.018, 1318, 0.003, 1324, 0.0, 1326, 0.03, 1327, 0.036, 1328, 0.019, 1330, 0.0,
}
Clockwork.LAMP = {
    1152, 0.0, 1153, 0.9, 1158, 1.0, 1160, 0.0, 1194, 0.0, 1195, 1.0, 1198, 0.95, 1199, 0.62, 1200, 1.0, 1211, 0.92, 1212, 0.5,
    1213, 0.0, 1215, 0.94, 1217, 0.8, 1219, 0.35, 1221, 0.26, 1225, 0.05, 1227, 0.10, 1230, 0.0,
}
function Clockwork.at(curve, frame)
    if frame <= curve[1] then return curve[2] end
    for i = 3, #curve, 2 do
        if frame < curve[i] then
            return lerp(curve[i - 1], curve[i + 1], (frame - curve[i - 2]) / (curve[i] - curve[i - 2]))
        end
    end
    return curve[#curve]
end
function Clockwork.discharge(dt, z)
    local c = ConceptLoop
    local before = c.hall_beat or 1146
    local beat = before + dt * 29.97003 * (z > 7.3 and 1.22 or 1)
    if beat < 1284 and beat >= 1232 then
        beat = z >= 8.55 and 1284.5 or (beat >= 1247 and 1157 or beat)
    end
    c.hall_beat = beat
    local function crossed(f) return before < f and beat >= f end
    for i, f in ipairs({1153, 1159, 1184, 1195, 1285}) do
        if crossed(f) then
            local far = f == 1153 or f == 1195
            StageScene.PlayAudio(i % 2 == 0 and "relay_2" or "relay_1", far and {0.06, 2.75, 13.56} or {0.06, 2.72, 8.25},
                                 f == 1285 and 0.74 or 0.40, false, "world")
            if f == 1285 then Fox.Log("P1E_EVENT:hall_discharge") end
        end
    end
    local ahead = clamp(z + 0.75, 7.90, 10.70)
    if c.beat_hold or not c.key_z or crossed(1158) or crossed(1182) or crossed(1284) then c.key_z = ahead end
    beat = c.beat_hold or beat
    local key, lamp = Clockwork.at(Clockwork.KEY, beat), Clockwork.at(Clockwork.LAMP, beat)
    if StageScene.ReducedFlashing() then
        local swell = 0.33 + 0.07 * math.sin(beat * 0.052) + 0.10 * smoothstep((beat - 1284) / 45) * (1 - smoothstep((beat - 1330) / 60))
        c.hall_key = lerp(c.hall_key or 0, swell, 1 - math.exp(-dt * 1.6))
        c.hall_lamp = lerp(c.hall_lamp or 0, 0.45, 1 - math.exp(-dt * 1.2))
        c.key_z = lerp(c.key_z, ahead, 1 - math.exp(-dt * 1.2))
        return c.hall_key, c.hall_lamp
    end
    return math.max(key, 0.052 + 0.012 * math.sin(beat * 0.81) * math.sin(beat * 0.23)), math.max(lamp, 0.06)
end
Clockwork.LAST = {
    1449, 0, 1450, 1.0, 1452, 0.53, 1454, 0.73, 1456, 0.70, 1458, 0.55, 1460, 0.73, 1462, 0.62, 1464, 0.49, 1466, 0.65, 1468, 0.42,
    1470, 0.42, 1472, 0.36, 1474, 0.20, 1476, 0.27, 1478, 0.27, 1480, 0.16, 1484, 0.12, 1488, 0.08, 1494, 0,
}
function Clockwork.last_strike(dt, z)
    local c = ConceptLoop
    if c.beat_hold then return Clockwork.at(Clockwork.LAST, c.beat_hold) end
    if StageScene.ReducedFlashing() then return 0.42 end
    local before = c.last_beat or 1440
    if before == 1440 and (z < 12.0 or (c.hall_beat or 0) < 1330) then return 0 end
    c.last_beat = before + dt * 29.97003
    if before < 1449 and c.last_beat >= 1449 then
        StageScene.PlayAudio("relay_2", {0.06, 2.72, 12.90}, 0.62, false, "world")
    end
    if c.last_beat > 1640 then c.last_beat = 1440 end
    return Clockwork.at(Clockwork.LAST, c.last_beat)
end
Clockwork.CORNER = { -0.15, 0.08, 0.92, 104, 36, 5.85 }
Clockwork.SPILL = 270
function Clockwork.hall(dt, z, worms)
    local previous = ConceptLoop.hall_cue or 1095.0
    local distance = clamp((z - 6.52) / 8.0, 0, 1)
    local goal = 1095 + distance * 294
    local clock = math.min(1173 + 105 * distance, previous + dt * 29.97003)
    local fi = math.min(previous + dt * 61, math.max(previous, clock, goal))
    ConceptLoop.hall_cue = fi
    if not ConceptLoop.arch_drawn and fi >= 1101 then
        ConceptLoop.arch_drawn = true
        ConceptLoop.arch_start = ConceptLoop.time
        ConceptLoop.toy_frame = 1150
        Clockwork.air = 1
        Clockwork.visible(true)
        StageScene.SetPropVisible("toy_set_glow_static", true)
        Fox.Log("P1E_EVENT:arch_revealed")
    end
    local function rise(a, b) return smoothstep((fi - a) / (b - a)) end
    local wake = rise(1095, 1155)
    local stay = 1 - rise(1289, 1334)
    local dusk = rise(1290, 1357)
    local motor = rise(1287, 1359)
    local power = 0.055 * rise(1101, 1140) + 0.945 * motor
    local lamps = rise(1101, 1126)
    Clockwork.march(dt, z)
    if previous < 1116 and fi >= 1116 then
        Fox.Log("P1E_EVENT:hall_lit")
    end
    Clockwork.set_power(power, math.max(lamps, power))
    local key, lamp = Clockwork.discharge(dt, z)
    key, lamp = key * stay * wake, lamp * stay * wake
    local shade = lerp(0.146, 1, wake) * lerp(1, lerp(1.0, 0.42, smoothstep((z - 12.5) / 1.3)), dusk)
    local spent = smoothstep(((ConceptLoop.beat_hold or ConceptLoop.hall_beat or 1146) - 1298) / 34)
    local late = math.max(dusk, spent)
    Clockwork.hall_surface(shade)
    apply_swarm_frame(996.0 + worms * 29.97003, key, fi)
    local back = (1 - 0.72 * wake) * (1 - dusk)
    StageScene.SetLight("L_door2_p1c_fill", back > 0, 700 * back, 0.72, 0.86, 1)
    StageScene.SetLight("Light_Window1_DaylightKey", back > 0, 720 * back, 0.64, 0.82, 1)
    StageScene.SetLight("Light_Corridor_MidFill", back > 0, 660 * back, 0.68, 0.84, 1)
    StageScene.SetLightPos("L_door2_slant", -0.16, 2.70, ConceptLoop.key_z)
    StageScene.SetLightAim("L_door2_slant", 0.80, -0.25, 0.13, 94, 30, 4.2)
    StageScene.SetLightScales("L_door2_slant", 1, 1)
    local free = lerp(1, 0.46, smoothstep((ConceptLoop.key_z - 7.9) / 0.8))
    StageScene.SetLight("L_door2_slant", key > 0, 7700 * key * free, 1, 0.968, 0.89)
    StageScene.SetLightPos("L_door2_daylight", 0.26, 2.70, ConceptLoop.key_z)
    StageScene.SetLightAim("L_door2_daylight", -0.80, -0.23, 0.13, 94, 28, 4.2)
    StageScene.SetLightScales("L_door2_daylight", 1, 1)
    StageScene.SetLight("L_door2_daylight", key > 0, 7300 * key * free, 1, 0.968, 0.89)
    StageScene.SetLightPos("L_door2_front", 0.06, 1.95, 8.05)
    StageScene.SetLightAim("L_door2_front", 0, -0.12, -1, 164, 120, 4.4)
    StageScene.SetLightScales("L_door2_front", 0.3, 1)
    StageScene.SetLight("L_door2_front", key > 0, 190 * key, 1, 0.965, 0.90)
    local rest = (45 + 420 * Clockwork.last_strike(dt, z)) * spent * (1 - smoothstep((z - 13.7) / 0.9))
    StageScene.SetLightPos("Light_Window1_SkyBounce", 0.06, lerp(1.70, 2.60, spent), lerp(8.75, 12.90, spent))
    StageScene.SetLightAim("Light_Window1_SkyBounce", -0.35 * spent, lerp(-0.25, -0.08, spent), 1, 168, 120, 6.5)
    StageScene.SetLight("Light_Window1_SkyBounce", key + rest > 0, 420 * key + rest, 0.95 - 0.13 * spent, 0.98 - 0.03 * spent, 0.98)
    StageScene.SetLightPos("Light_Window1_FloorBounce", 0.06, 1.90, 9.90)
    StageScene.SetLightAim("Light_Window1_FloorBounce", 0, -1, 0.10, 130, 60, 4.2)
    StageScene.SetLightScales("Light_Window1_FloorBounce", 0.35, 1)
    StageScene.SetLight("Light_Window1_FloorBounce", key + lamp > 0, 2100 * key + 1100 * lamp, 1, 0.93, 0.80)
    StageScene.SetLightPos("L_seg1_ambient", 0.06, 1.25, 12.60)
    StageScene.SetLightAim("L_seg1_ambient", 0, -1, 0, 0, 0, 6.0)
    StageScene.SetLight("L_seg1_ambient", key > 0, 2300 * key, 0.66, 0.86, 1)
    StageScene.SetLightScales("L_seg1_bulb", 1, 1)
    StageScene.SetLightPos("L_seg1_bulb", 0.064, 2.36, 12.62)
    StageScene.SetLightAim("L_seg1_bulb", 0, -1, 0, 0, 0, 7.5)
    StageScene.SetLight("L_seg1_bulb", lamp > 0, 3600 * lamp, 0.99, 0.98, 0.90)
    StageScene.SetPropVisible("set_1e_lamp_glow", true)
    StageScene.SetPropTint("set_1e_lamp_glow", 1, 0.97, 0.90, lamp)
    StageScene.SetPropVisible("set_1e_lamp_halo", true)
    StageScene.SetPropTint("set_1e_lamp_halo", 1, 0.97, 0.90, 0.30 * lamp)
    StageScene.SetPropTint("toy_set_glow_static", 1, 1, 1, lamps)
    local strip = (0.10 + key + 0.7 * lamp) * (1 - rise(1300, 1350))
    StageScene.SetLightPos("L_1g_flash", -2.30, 1.10, 16.95)
    StageScene.SetLightAim("L_1g_flash", 0.74, -0.66, 0.02, 40, 12, 3.2)
    StageScene.SetLightScales("L_1g_flash", 0.2, 1)
    StageScene.SetLight("L_1g_flash", strip > 0, 420 * strip * lamps, 1, 0.80, 0.50)
    if motor > 0 then
        apply_shot1g_frame(1757, true)
    else
        StageScene.SetPropVisible("toy_set_haze_purple", true)
        StageScene.SetPropTint("toy_set_haze_purple", 0.90, 0.66, 1.75, 0.40 * lamps)
    end
    if power < 1 then
        local bounce = lerp(345, Clockwork.SPILL, late) + (760 * (1 - spent) + 760 * lamp + 300 * key + 15 * dusk) * (1 - rise(1336, 1359))
        local aim = Clockwork.CORNER
        StageScene.SetLightScales("Light_Corridor_1E_CornerSpill", 0.07 + 0.16 * (1 - late), 1)
        StageScene.SetLightPos("Light_Corridor_1E_CornerSpill", 0.24 - 0.18 * (1 - late), 1.97, 14.35 + 0.45 * (1 - late))
        StageScene.SetLightAim("Light_Corridor_1E_CornerSpill", aim[1] * late, lerp(-0.72, aim[2], late), lerp(0.86, aim[3], late),
                               lerp(118, aim[4], late), lerp(62, aim[5], late), aim[6])
        StageScene.SetLight("Light_Corridor_1E_CornerSpill", wake > 0, wake * bounce, lerp(0.56, 0.52, late), lerp(0.67, 0.65, late), lerp(0.80, 0.88, late))
    end
    if dusk < 1 then
        apply_look(LOOK_1E, false)
        StageScene.SetBloom(lerp(0.90, 1.77, dusk), lerp(1.15, 0.55, dusk), lerp(1.65, 2.85, dusk))
        StageScene.SetAtmosphere(lerp(0.0125, 0.036, dusk), 0.44 - 0.10 * dusk, 0.50 - 0.20 * dusk, 0.60 + 0.02 * dusk,
                                 2.2, 17 - 5 * dusk, lerp(0.0078, 0.0024, dusk), lerp(0.0098, 0.0018, dusk), lerp(0.0125, 0.0052, dusk))
        local lift = lerp(0.024 + 0.012 * wake, 0.016, dusk)
        StageScene.SetFilmicGrade(0.90, 0.94 + 0.06 * wake, lerp(0.34, 0.12, wake * (1 - dusk)), 0.94, 0.94, 0.96, 1.02, 1.02, 1 - 0.015 * wake * (1 - dusk), 0.95 - 0.03 * wake * (1 - dusk), lift, lift * 1.17, lift * 1.49)
        StageScene.SetGrade(0.88 + 0.10 * wake, 0.96 + 0.03 * wake, 1.06 - 0.05 * wake, lerp(lerp(-1.63, -1.55, wake), 0.09, dusk), 0.56, 0.90,
                            0.012 + 0.002 * dusk, 0.015 + 0.001 * dusk, 0.020 + 0.006 * dusk, 0.80 + 0.02 * wake, true)
    end
    return motor >= 1
end
function Clockwork.return_light(dt, z)
    local c = ConceptLoop
    if (c.hall_cue or 0) < 1334 or c.end_set_active then return end
    local returning = 1 - smoothstep((z - 10.7) / 4.2)
    local fallen = c.shot1g_started and smoothstep(((c.collapse_t or 0) - 1.55) / 1.12) or 0
    local ambush = c.phase == "ambush" or c.phase == "chase_toys"
    local lift = ambush and smoothstep(((c.hsh_ambush_fi or 1874) - 1874) / 8) or 0
    local reach = c.phase == "chase_toys" and 1
        or (ambush and smoothstep(((c.hsh_ambush_fi or 1874) - 1936) / 24) or 0)
    local target = math.max(returning * 0.79, fallen * 0.57 + reach * 0.10)
    local k = 1 - math.exp(-dt * 3.75)
    c.return_level = lerp(c.return_level or 0, target, k)
    local duty = smoothstep((c.hall_cue - 1334) / 25)
    local level = (0.108 + c.return_level) * duty
    StageScene.SetLightPos("L_seg1_ambient", -0.12, 2.13, 11.15)
    StageScene.SetLightAim("L_seg1_ambient", 0, -1, 0, 0, 0, 5.25)
    StageScene.SetLight("L_seg1_ambient", true, 930 * level, 0.83, 0.89, 0.99)
    StageScene.SetLightPos("L_seg1_bulb", 0.064, 2.36, 13.35)
    StageScene.SetLightAim("L_seg1_bulb", 0, -1, 0, 0, 0, 4.18)
    StageScene.SetLight("L_seg1_bulb", true, 785 * level, 1, 0.94, 0.84)
    StageScene.SetPropTint("set_1e_lamp_glow", 1, 0.95, 0.89, 0.105 * level)
    StageScene.SetPropTint("set_1e_lamp_halo", 1, 0.95, 0.89, 0.08 * level)
    StageScene.SetLightPos("L_door2_front", -0.28, 1.97, 8.44)
    StageScene.SetLightAim("L_door2_front", 0.15, -0.42, -0.90, 132, 80, 6.8)
    StageScene.SetLight("L_door2_front", true, 390 * level, 0.71, 0.84, 1)
    local pool = duty * c.return_level
    if pool > 0.001 then
        StageScene.SetLightPos("Light_Window1_FloorBounce", 0.06, 1.63, 11.52)
        StageScene.SetLightAim("Light_Window1_FloorBounce", 0, -1, 0.11, 118, 66, 4.7)
        StageScene.SetLightScales("Light_Window1_FloorBounce", 0.49, 1)
        StageScene.SetLight("Light_Window1_FloorBounce", true, 1050 * pool, 0.92, 0.87, 0.79)
    end
    if c.phase ~= "corridor" and c.swarm_start then
        local motion = 996.0 + (c.time - c.swarm_start) * 29.97003
        apply_swarm_frame(motion, level, 1389)
    end
    if fallen <= 0 then return end
    StageScene.SetLightPos("L_1g_slug_olive", -6.29, 1.77, 16.59)
    StageScene.SetLightAim("L_1g_slug_olive", 0, -1, 0, 0, 0, 7.6)
    StageScene.SetLightScales("L_1g_slug_olive", 0.19, 1)
    StageScene.SetLight("L_1g_slug_olive", true, 230 * fallen * (1 - 0.6 * reach) + 40 * reach, 0.63, 0.74, 0.92)
    StageScene.SetLightPos("L_1g_flash", -2.78, 2.62, 16.55)
    StageScene.SetLightAim("L_1g_flash", -0.76, -0.64, 0.10, 174, 12, 5.85)
    StageScene.SetLightScales("L_1g_flash", 0.24, 1)
    StageScene.SetLight("L_1g_flash", true, (124 + 96 * lift) * fallen + 90 * reach, 0.64, 0.80, 0.92)
    StageScene.SetLightPos("L_1c_gloss", -0.30, 2.31, 15.82)
    StageScene.SetLightAim("L_1c_gloss", -0.58, -0.69, 0.35, 172, 20, 4.65)
    StageScene.SetLightScales("L_1c_gloss", 0.21, 1)
    StageScene.SetLight("L_1c_gloss", true, (55 + 77 * lift) * fallen + 120 * reach, 0.88, 0.91, 0.98)
end
function ConceptLoop.OnEnter()
    ConceptLoop.forced_hold = false
    ConceptLoop.end_set_active = false
    ConceptLoop.end_keyframes = nil
    ConceptLoop.end_lamp_off = false
    ConceptLoop.end_door_state = "wait"
    ConceptLoop.end_door_t = 0.0
    ConceptLoop.end_smoke_fi = 2150.0
    ConceptLoop.end_fade_started = false
    ConceptLoop.end_fade_t = 0.0
    ConceptLoop.door3_rattle_cd = 0.0
    ConceptLoop.end_chase_flag_fired = false
    ConceptLoop.end_lisa_caught = false
    ConceptLoop.end_in_stairs_prev = false
    ConceptLoop.end_fan_angles = { 22.0, 58.0, 12.0 }
    ConceptLoop.end_pos_log_acc = 0.0
    ConceptLoop.child_head_enabled = StageScene.GetConceptFlag("child_head")
    ConceptLoop.child_head_loaded = false
    ConceptLoop.fig1c_loaded = false
    ConceptLoop.fig1c_poses = nil
    ConceptLoop.fig1c_key_energies = nil
    ConceptLoop.shot1c_door_angles = nil
    StageScene.SetBigZoom(false, 2.0)
    ConceptLoop.child_body_enabled = StageScene.GetConceptFlag("child_body")
    ConceptLoop.child_body_loaded = false
    ConceptLoop.shot1g_loaded = false
    ConceptLoop.shot1g_started = false
    ConceptLoop.shot1g_fi = 1700.0
    ConceptLoop.shot1g_flash_logged = false
    ConceptLoop.shot1g_retract_logged = false
    ConceptLoop.shot1g_collapse_logged = false
    ConceptLoop.shot1g_sprawled_logged = false
    ConceptLoop.hsh_main_loaded = false
    ConceptLoop.hsh_end_loaded = false
    ConceptLoop.hsh_ambush_stage = "none"
    ConceptLoop.hsh_ambush_fi = 1874.0
    ConceptLoop.hsh_reach_anchor_x = HSH_HAND_REACH_ANCHOR[1]
    ConceptLoop.hsh_chase_active = false
    ConceptLoop.hsh_chase_x = -7.6
    ConceptLoop.hsh_chase_z = 2.2
    ConceptLoop.hsh_chase_dist = 0.0
    ConceptLoop.hsh_grab_active = false
    ConceptLoop.hsh_grab_fi = 1.0
    ConceptLoop.hsh_grab_pos = { 0.0, 0.0, 0.0 }
    ConceptLoop.hsh_grab_yaw = 90.0
    ConceptLoop.hsh_grab_end_set = false
    ConceptLoop.back_pool = 0.0
    ConceptLoop.sill_adaptation = 0.0
    ConceptLoop.proof_head_before_loaded = false
    ConceptLoop.proof_body_before_loaded = false
    ConceptLoop.child_head_pos = { 1.40, 0.102, 6.22 }
    ConceptLoop.child_head_rot = { -90.0, 90.0, 0.0 }
    ConceptLoop.child_head_scale = { 1.0, 1.0, 1.0 }
    ConceptLoop.time = 0.0
    ConceptLoop.door2_near = 0.0
    ConceptLoop.door2_call = nil
    ConceptLoop.door2_calls = 0
    ConceptLoop.shot1g_wait = 0.0
    ConceptLoop.phase = "intro"
    ConceptLoop.phase_t = 0.0
    ConceptLoop.ball_impacts_seen = 0
    ConceptLoop.next_mouth, ConceptLoop.mouth_index = 0, 0
    ConceptLoop.robot_hit = nil
    for _, toy in ipairs(Clockwork) do toy.last_step = nil end
    ConceptLoop.spawn_door_rattle_cd = 0.0
    ConceptLoop.door1_rattle_cd = 0.0
    ConceptLoop.door2_rattle_cd = 0.0
    ConceptLoop.door2_locked = false
    ConceptLoop.door2_open_deg = 0.0
    ConceptLoop.p1c_played = false
    ConceptLoop.ball_entered_fired = false
    ConceptLoop.p1c_flash_prev = false
    ConceptLoop.p1c_slam_pushed = false
    ConceptLoop.p1c_pos_log_acc = 0.0
    ConceptLoop.window_dimmed = false
    ConceptLoop.kneel_collapsed = false
    ConceptLoop.collapse_t = 0.0
    ConceptLoop.basement_opened = false
    ConceptLoop.bdoor_t = 0.0
    ConceptLoop.monster_rushing = false
    ConceptLoop.monster_z = 13.5
    ConceptLoop.fan_angle = 0.0
    ConceptLoop.audio_handles = {}
    ConceptLoop.room_mix = { distance = 0, descent = 0 }
    ConceptLoop.pawl = 0
    for _, part in ipairs(Clockwork) do part.last_step = nil end
    ConceptLoop.exertion = nil
    ConceptLoop.worms_audio_started = false
    ConceptLoop.fog = copy_fog(FOG_SEG1)
    ConceptLoop.look = copy_look(LOOK_SEG1)
    ConceptLoop.markers = {
        spawn_door   = marker("spawn_door",          {  0.064, 1.00, -1.60 }),
        door1        = marker("door1",               {  1.10, 1.05,  2.02 }),
        door2        = marker("door2_hinge",         {  1.18, 0.00,  6.82 }),
        ball_origin  = marker("ball_origin",         {  0.46, 0.11,  6.38 }),
        ball_contact = marker("ball_door_contact",   {  0.99, 0.11,  6.38 }),
        ball_catch   = marker("ball_catch",          {  1.68, 0.11,  6.42 }),
        head         = marker("head_jumpscare",      {  1.95, 0.00,  6.42 }),
        robot        = marker("toy_robot",           { -4.45, 0.00, 16.30 }),
        kneel        = marker("kneeling_figure",     {-11.55, 0.00, 16.40 }),
        hand         = marker("giant_hand",          {-12.20, 1.55, 16.40 }),
        bdoor        = marker("basement_door_hinge", {-14.50, 0.00,  2.25 }),
        exit_stairs  = marker("stairwell_exit",      {-18.40,-2.40,  1.80 }),
    }
    StageScene.SetLook("concept", 1.0)
    StageScene.SetBloom(0.62, 1.48, 1.45)
    StageScene.SetDofFocusTarget(false, 0.0, 0.0, 0.0)
    apply_look(ConceptLoop.look, false)
    StageScene.SetGrade(0.98, 1.00, 1.02, 1.95, 0.54, 0.86, 0.004, 0.007, 0.010, 0.78, false)
    apply_fog(ConceptLoop.fog)
    StageScene.SetTitleOverlay("P.T.", "Concept movie", 1.0, 0.0)
    if ConceptLoop.child_body_enabled then
        ensure_child_body_loaded()
    end
    reset_default_props()
    reset_default_lights()
    ConceptLoop.ball_cycle_t = 0.51
    ConceptLoop.intro_x, ConceptLoop.intro_z = nil, nil
    ConceptLoop.reveal_time = nil
    ConceptLoop.saw_ball_strike = false
    ConceptLoop.hall_cue = nil
    ConceptLoop.hall_beat = nil
    ConceptLoop.key_z = nil
    ConceptLoop.last_beat = nil
    ConceptLoop.arch_start = nil
    Clockwork.face_x, Clockwork.face_z = nil, nil
    Clockwork.brake_time = nil
    ConceptLoop.toy_reveal = 0.0
    ConceptLoop.toy_chuckle = false
    ConceptLoop.ball_rest = nil
    Clockwork.prepare()
    StageScene.SetPropTint("pt_door1_leaf", 0.185, 0.230, 0.270, 1.0)
    ConceptLoop.ball_release = false
    ConceptLoop.door2_hinge_fired = false
    ConceptLoop.door2_watch = 0.0
    StageScene.SetPropVisible("green_ball", true)
    StageScene.SetPropTransform("green_ball", -0.1445, 0.089, 5.622, 0.0, 0.0, 0.0, 0.95, 0.95, 0.95)
    StageScene.SetPropTint("green_ball", 0.92, 0.94, 0.52, 1.0)
    StageScene.SetPropTransform("purple_ball", 0.494, 0.098, 6.175, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    ConceptLoop.audio_handles.intro = StageScene.PlayAudio("intro_drone", nil, 0.85, false, "")
    ConceptLoop.audio_handles.amb   = StageScene.PlayAudio("school_air", nil, 0.9, true, "")
    ConceptLoop.audio_handles.yard  = StageScene.PlayAudio("playground", nil, 0.06, true, "")
    ConceptLoop.audio_handles.draft = StageScene.PlayAudio("window_draft", {-0.98, 1.76, 2.12}, 0.54, true, "")
end
function ConceptLoop.OnExit()
    for _, h in pairs(ConceptLoop.audio_handles or {}) do
        if h and h ~= 0 then StageScene.StopAudio(h, 0.25) end
    end
    StageScene.SetTitleOverlay("", "", 0.0, 0.0)
    StageScene.SetLook("default", 0.0)
end
local P1C_HEAD_PROPS = {
    "p1c_head_803", "p1c_head_824", "p1c_head_859",
    "p1c_head_868", "p1c_head_878", "p1c_head_892", "p1c_head_927",
}
local function read_track(name)
    local text = StageScene.ReadConceptFile(name)
    local chunk = text and (loadstring or load)(text, name)
    return chunk and chunk()
end
local function load_p1c_track()
    ConceptLoop.p1c_track = ConceptLoop.p1c_track or read_track("phase1c_track.lua")
    return ConceptLoop.p1c_track
end
local M_FLOOR_FIX = { [846] = -4.00, [847] = -3.82, [848] = -2.21, [849] = -2.21, [850] = 0.26, [851] = 3.27, [852] = 3.88, [853] = 3.78, [854] = 3.58, [855] = 3.64, [856] = 3.41, [857] = 2.63, [858] = 2.00, [859] = 1.51, [860] = 1.26, [861] = 1.69, [862] = 1.69, [863] = 0.00, [864] = 0.00, [865] = 0.00, [866] = 0.00, [867] = 0.00, [868] = 0.00, [869] = -0.37, [870] = -0.48, [871] = -0.50, [872] = 0.57, [873] = 0.97, [874] = 2.19, [875] = 3.18, [876] = 4.00, [877] = 4.00, [878] = 4.00, [879] = 4.00, [880] = 3.58, [881] = 4.00, [882] = 0.60, [883] = -0.04, [884] = 4.00, [885] = 4.00, [886] = 4.00, [887] = 4.00, [888] = 4.00, [889] = 4.00, [890] = 4.00, [891] = 2.40, [892] = 0.80, [893] = 0.00, [894] = 0.00, [895] = 0.00, [896] = 0.00, [897] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 }
M_K.push = {}
M_K.locked_hit = function(at)
    M_K.hit_n = (M_K.hit_n or 0) % 3 + 1
    StageScene.PlayAudio("door_locked_" .. M_K.hit_n, at, 1.0, false, "world")
end
M_K.door_push = function(key, inside, dx, dz, dt)
    local st = M_K.push[key]
    if not st then st = { t = 0.0, done = false }; M_K.push[key] = st end
    if not inside then st.t = 0.0; st.done = false; return false end
    if st.done then return false end
    if StageScene.IsPushingToward(dx, dz) then st.t = st.t + dt else st.t = 0.0 end
    if st.t > 0.15 then st.done = true; return true end
    return false
end
M_K.slant = 1.03
M_K.slant_cut = 0.42
M_K.slant_out = 0.40
M_K.reveal = 0.20
M_K.HS = {
    [777] = { 520, 0.41, 1, 1, 1, 1, 14, 586, 1 },
    [778] = { 294.8, 1.15, 1, 1, 1, 1, 14, 432, 1 },
    [779] = { 490.5, 0.67, 1, 1, 1, 1, 14, 444, 1 },
    [780] = { 520, 0.16, 1, 1, 1, 1, 14, 410, 1 },
    [781] = { 175.1, 1.15, 1, 1, 1, 1, 14, 239, 1 },
    [782] = { 199.4, 1.04, 1, 1, 1, 1, 14, 162, 1 },
    [783] = { 188.8, 0.31, 1, 1, 1, 1, 14, 131, 1 },
    [784] = { 119.7, 0.97, 1, 1, 1, 1, 14, 90.8, 1 },
    [785] = { 78.32, 1.14, 1, 1, 1, 1, 14, 61.9, 1 },
    [786] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [787] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [788] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [789] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [790] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [791] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [792] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [793] = { 78, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [794] = { 20.41, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [795] = { 18.12, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [796] = { 15.16, 0.82, 1, 1, 1, 1, 14, 51, 1 },
    [797] = { 14.73, 1.12, 1, 1, 1, 1, 14, 51, 1 },
    [798] = { 11.42, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [799] = { 12.53, 1.15, 1, 1, 1, 1, 14, 51, 1 },
    [800] = { 21.47, 1.13, 1, 1, 1, 1, 14, 51, 1 },
    [801] = { 50.65, 1.03, 1, 1, 1, 1, 14, 51, 1 },
    [802] = { 55.75, 1.02, 1, 1.74, 4, 0.12, 0.03, 134, 0.765 },
    [803] = { 110, -0.25, 1.51, 2.9, 0.788, 0.323, 2.755, 242, 0.947 },
    [804] = { 110, -0.25, 1, 1.33, 0.661, 0.483, 5.506, 226, 0.749 },
    [805] = { 42.16, 1.04, 0.955, 1.63, 0.744, 2.05, 0.03, 246, 0.924 },
    [806] = { 53.3, 1.15, 0.628, 1.14, 0.791, 0.95, 0.03, 337, 1.01 },
    [807] = { 52.87, 1.15, 0.519, 1.32, 0.753, 0.558, 0.03, 299, 0.753 },
    [808] = { 25.73, 1.15, 0.844, 1.79, 0.737, 0.99, 0.03, 179, 1.16 },
    [809] = { 24.46, 1.15, 0.886, 2.94, 0.562, 4.26, 0.03, 111, 0.722 },
    [810] = { 22.65, 1.15, 0.992, 3.2, 0.571, 5, 0.03, 86.8, 0.853 },
    [811] = { 25.21, 1.15, 0.936, 2.69, 0.665, 5, 0.03, 81.1, 1.02 },
    [812] = { 29.99, 1.15, 0.868, 2.25, 0.584, 3.88, 0.03, 99.5, 0.749 },
    [813] = { 45.77, 1.15, 0.553, 1.75, 0.559, 0.895, 0.03, 115, 0.844 },
    [814] = { 61.99, 1.06, 0.636, 2.29, 0.542, 4.07, 0.03, 136, 0.989 },
    [815] = { 57.12, 1.15, 0.447, 2.52, 1.33, 0.12, 0.03, 88, 0.883 },
    [816] = { 29.61, 0.93, 2.4, 4.84, 1.21, 0.12, 0.03, 70.6, 0.926 },
    [817] = { 31.81, 0.95, 1, 4.37, 1.23, 0.12, 0.03, 76.5, 1.07 },
    [818] = { 34.08, 0.96, 1, 3.14, 1.49, 0.12, 0.03, 82, 1.08 },
    [819] = { 37.12, 1.00, 1, 2.71, 1.49, 0.12, 0.03, 85.9, 1.28 },
    [820] = { 39.78, 1.01, 1, 2.03, 1.23, 0.12, 0.03, 90.3, 1.28 },
    [821] = { 97.73, 1.15, 0.35, 1.05, 1.03, 0.12, 0.03, 95.9, 1.28 },
    [822] = { 99.96, 1.03, 0.35, 0.645, 0.901, 0.12, 0.03, 151, 1.28 },
    [823] = { 310.1, 0.52, 0.376, 0.719, 0.588, 1.11, 0.03, 362, 0.861 },
    [824] = { 520, -0.25, 0.445, 1.34, 0.15, 1.42, 0.03542, 518, 0.733 },
    [825] = { 309.2, 0.55, 0.464, 0.907, 0.351, 1.63, 0.038, 383, 1.01 },
    [826] = { 276.5, 0.85, 0.509, 0.791, 0.49, 1.74, 0.04089, 239, 1.28 },
    [827] = { 249.3, 0.81, 0.497, 0.576, 0.528, 1.33, 0.03, 281, 1.28 },
    [828] = { 245.2, 0.74, 0.409, 0.606, 0.525, 1.12, 0.7603, 524, 1.28 },
    [829] = { 284.7, 0.63, 0.458, 1.11, 0.473, 1.46, 10.67, 716, 0.941 },
    [830] = { 359.3, 0.03, 0.464, 1, 0.402, 1.61, 26, 799, 0.81 },
    [831] = { 271.9, 0.68, 0.391, 0.467, 0.631, 1.19, 0.3629, 741, 1.28 },
    [832] = { 182.5, 0.86, 0.393, 0.396, 0.672, 0.85, 0.03, 695, 1.28 },
    [833] = { 307.3, 0.56, 0.509, 0.636, 0.596, 1.85, 23.23, 768, 1.18 },
    [834] = { 302.2, 0.57, 0.396, 0.509, 0.648, 1.5, 19.66, 797, 1.28 },
    [835] = { 297.6, 0.58, 0.364, 0.341, 0.672, 1.35, 21.86, 796, 1.28 },
    [836] = { 305.9, 0.58, 0.434, 0.479, 0.673, 1.56, 26, 810, 1.28 },
    [837] = { 314.6, 0.65, 0.468, 0.453, 0.661, 1.46, 26, 824, 1.28 },
    [838] = { 324.1, 0.58, 0.518, 0.432, 0.653, 1.57, 26, 829, 1.28 },
    [839] = { 330.4, 0.51, 0.616, 0.41, 0.642, 1.67, 26, 834, 1.28 },
    [840] = { 339.2, 0.50, 0.645, 0.4, 0.639, 1.59, 26, 851, 1.28 },
    [841] = { 347.2, 0.62, 0.727, 0.486, 0.644, 1.55, 26, 875, 1.28 },
    [842] = { 351.6, 0.48, 0.892, 0.366, 0.617, 1.94, 26, 888, 1.28 },
    [843] = { 361.9, 0.44, 0.938, 0.412, 0.61, 1.95, 26, 850, 1.28 },
    [844] = { 368.3, 0.17, 1.02, 0.321, 0.634, 2.23, 26, 728, 1.28 },
    [845] = { 368.3, 0.19, 1.1, 0.283, 0.666, 2.28, 26, 529, 1.28 },
    [846] = { 368.3, 0.13, 1.07, 0.261, 0.666, 2.32, 26, 416, 1.28 },
    [847] = { 367, -0.01, 1.15, 0.259, 0.643, 2.22, 26, 363, 1.28 },
    [848] = { 361.9, -0.01, 1.3, 0.256, 0.636, 2.1, 26, 322, 1.21 },
    [849] = { 361, 0.13, 1.24, 0.253, 0.628, 1.92, 26, 303, 1.28 },
    [850] = { 351.9, -0.00, 1.31, 0.299, 0.633, 1.68, 26, 321, 1.28 },
    [851] = { 346.1, 0.05, 1.51, 0.335, 0.639, 1.65, 26, 381, 1.15 },
    [852] = { 332.1, -0.25, 1.44, 0.284, 0.65, 1.63, 26, 386, 1.27 },
    [853] = { 303.9, 0.35, 1.25, 0.321, 0.698, 1.54, 26, 359, 1.28 },
    [854] = { 290.4, 0.55, 1.07, 0.34, 0.745, 1.64, 26, 340, 1.28 },
    [855] = { 277.6, 0.52, 0.953, 0.355, 0.766, 1.18, 26, 325, 1.28 },
    [856] = { 258.7, 0.57, 1.29, 0.405, 0.796, 1.19, 26, 317, 1.28 },
    [857] = { 218.1, 0.36, 1.57, 0.53, 0.863, 1.23, 26, 344, 1.28 },
    [858] = { 353.1, -0.25, 1.59, 0.477, 0.71, 1.26, 26, 410, 1.05 },
    [859] = { 405.4, 0.51, 1.31, 0.956, 0.796, 1.2, 26, 473, 1.18 },
    [860] = { 450.4, -0.25, 1.44, 1.04, 0.757, 1.89, 26, 530, 1.03 },
    [861] = { 503.6, -0.25, 1.21, 0.925, 0.719, 1.25, 26, 584, 1.13 },
    [862] = { 520, -0.25, 1.24, 1.06, 0.65, 1.21, 5, 500, 1.11 },
    [863] = { 78, -0.25, 0.35, 1.8, 1.08, 5, 0.03, 158, 1.28 },
    [864] = { 78, 0.92, 0.35, 1.8, 1.15, 5, 0.03, 51, 1.28 },
    [865] = { 78, 0.01, 0.35, 1.8, 1.16, 5, 0.03, 51, 1.25 },
    [866] = { 78, 0.50, 0.35, 1.8, 1.16, 5, 0.03, 51, 1.28 },
    [867] = { 78, -0.22, 0.353, 1.8, 1.18, 5, 0.03, 51, 0.983 },
    [868] = { 78, -0.25, 0.35, 1.8, 1.27, 5, 0.03, 51, 0.929 },
    [869] = { 36.23, 0.12, 2.4, 1.8, 0.634, 2.93, 5, 141, 1.01 },
    [870] = { 177.9, -0.25, 2.4, 1.8, 0.1, 4.64, 5, 272, 0.814 },
    [871] = { 153.2, 0.04, 2.4, 1.65, 0.132, 2.14, 5, 230, 0.702 },
    [872] = { 13.65, 0.17, 2.4, 1.77, 0.603, 2.46, 4.518, 128, 0.966 },
    [873] = { 25.37, 0.10, 2.4, 1.89, 0.334, 2.99, 5, 111, 0.796 },
    [874] = { 25.62, 0.11, 2.4, 1.72, 0.1, 2.25, 12.32, 127, 0.707 },
    [875] = { 35.66, -0.25, 2.4, 1.39, 0.1, 2.51, 16.67, 156, 0.753 },
    [876] = { 50.84, -0.19, 2.4, 1.22, 0.1, 3.05, 19.83, 196, 0.704 },
    [877] = { 94.91, -0.25, 2.4, 0.837, 0.1, 2.82, 26, 261, 0.741 },
    [878] = { 176.3, -0.25, 2.4, 0.522, 0.1, 2.71, 26, 278, 0.766 },
    [879] = { 39.34, -0.01, 2.4, 1.08, 0.1, 2.61, 11.72, 206, 0.854 },
    [880] = { 34.78, 0.04, 2.4, 1.28, 0.1, 1.99, 12.04, 181, 0.852 },
    [881] = { 30.63, 0.17, 2.4, 1.53, 0.1, 1.19, 11.64, 180, 0.771 },
    [882] = { 8.47, 1.15, 1.57, 1.6, 0.1, 1.04, 9.569, 170, 0.734 },
    [883] = { 8.699, 1.15, 2.26, 0.681, 0.1, 2.61, 26, 173, 0.649 },
    [884] = { 9.697, 1.15, 2.4, 0.643, 0.376, 0.868, 26, 195, 0.863 },
    [885] = { 12.12, 0.41, 2.4, 0.228, 0.757, 0.75, 26, 237, 1.51 },
    [886] = { 14.68, 0.41, 2.4, 0.169, 0.739, 0.678, 26, 287, 1.42 },
    [887] = { 17.37, -0.17, 2.4, 0.123, 0.814, 0.144, 26, 339, 1.7 },
    [888] = { 19.93, 0.26, 2.22, 0.121, 0.773, 0.144, 26, 388, 1.69 },
    [889] = { 22.29, 0.70, 1.9, 0.11, 0.793, 0.12, 26, 351, 1.48 },
    [890] = { 78, 0.01, 1.71, 0.0793, 1.03, 0.12, 26, 205, 1.7 },
    [891] = { 21.07, 0.70, 1.86, 0.0737, 0.874, 0.12, 26, 396, 1.5 },
    [892] = { 31.2, 0.70, 1.49, 0.0937, 0.801, 0.12, 26, 630, 1.23 },
    [893] = { 31.2, 0.70, 1.24, 0.0789, 0.891, 0.12, 26, 570, 1.24 },
    [894] = { 123.4, 0.65, 1.22, 0.0179, 1, 0.12, 26, 250, 1.7 },
    [895] = { 122.9, -0.18, 1.27, 0.015, 0.978, 0.12, 26, 144, 1.13 },
    [896] = { 124.2, -0.25, 0.675, 0.015, 0.98, 0.12, 26, 145, 0.875 },
}
function M_K.hs(i)
    local t = M_K.ft or 0.0
    if t < 777.0 or t > 896.0 or not next(M_K.HS) or (i == 7 and t < 802.0) then return nil end
    local k = math.floor(t)
    local a, b = M_K.HS[k], M_K.HS[k + 1] or M_K.HS[k]
    if not a or not a[i] then return nil end
    return a[i] + ((b[i] or a[i]) - a[i]) * (t - k)
end
M_K.HE = {
    [897] = { 0.0747, 1.03, 0.744, 1, 1 },
    [898] = { 0.0919, 1.02, 0.952, 1, 1 },
    [899] = { 0.0951, 1.16, 0.879, 1, 1 },
    [900] = { 0.137, 1.29, 0.806, 1, 1 },
    [901] = { 0.17, 1.3, 0.4, 5, 0.598 },
    [902] = { 0.601, 1.3, 0.489, 2.09, 0.492 },
    [903] = { 1.42, 1.08, 0.739, 0.398, 0.542 },
    [904] = { 0.873, 1.3, 0.56, 0.779, 0.486 },
    [905] = { 0.668, 1.3, 0.592, 0.73, 0.491 },
    [906] = { 0.67, 0.906, 0.669, 0.753, 0.625 },
    [907] = { 0.61, 1.02, 0.62, 0.66, 0.558 },
    [908] = { 0.126, 0.893, 0.4, 4.78, 0.45 },
    [909] = { 0.131, 0.814, 0.4, 5, 0.45 },
    [910] = { 0.128, 0.742, 0.4, 4.96, 0.45 },
    [911] = { 1.05, 0.773, 0.616, 0.586, 0.632 },
    [912] = { 2.16, 0.817, 0.679, 0.265, 0.588 },
    [913] = { 0.911, 0.743, 0.4, 0.348, 0.738 },
    [914] = { 4, 0.791, 0.4, 0.282, 0.563 },
    [915] = { 3.04, 0.772, 0.649, 0.35, 0.546 },
    [916] = { 1.21, 0.806, 1.57, 0.562, 0.575 },
    [917] = { 1.13, 0.821, 2.6, 0.812, 0.566 },
    [918] = { 0.685, 0.806, 0.872, 1.29, 0.784 },
    [919] = { 0.478, 0.787, 0.993, 1.51, 0.645 },
    [920] = { 0.606, 0.72, 1.04, 1.6, 0.746 },
    [921] = { 0.456, 0.742, 1, 2, 0.647 },
    [922] = { 0.451, 0.72, 1.04, 1.92, 0.599 },
    [923] = { 0.528, 0.72, 1.08, 1.88, 0.642 },
    [924] = { 0.569, 0.72, 1.09, 1.77, 0.67 },
    [925] = { 0.699, 0.72, 1.04, 1.74, 0.698 },
    [926] = { 0.887, 0.72, 1, 1.25, 0.697 },
    [927] = { 1.28, 0.72, 0.993, 0.718, 0.678 },
    [928] = { 1.38, 0.755, 0.957, 0.628, 0.639 },
    [929] = { 1.42, 0.834, 1.03, 0.684, 0.659 },
    [930] = { 1.34, 0.807, 0.952, 0.837, 0.613 },
    [931] = { 0.517, 0.72, 1.07, 0.627, 0.555 },
    [932] = { 1.6, 0.72, 1.01, 0.513, 0.621 },
    [933] = { 0.58, 0.72, 1.14, 0.438, 0.485 },
    [934] = { 0.744, 0.72, 1.2, 0.438, 0.461 },
    [935] = { 1.9, 1.16, 0.757, 0.503, 0.547 },
    [936] = { 2.68, 0.72, 0.976, 0.457, 0.525 },
    [937] = { 2.54, 0.72, 0.494, 0.458, 0.525 },
}
function M_K.he(i)
    local t = M_K.ft or 0.0
    if t < 897.0 or t > 937.0 then return 1.0 end
    local k = math.floor(t)
    local a, b = M_K.HE[k], M_K.HE[k + 1] or M_K.HE[k]
    if not a then return 1.0 end
    return a[i] + (b[i] - a[i]) * (t - k)
end
M_K.REVEAL_K = { {802.0, 14.0}, {860.0, 14.0}, {868.0, 10.0}, {885.0, 14.0}, {892.0, 24.0}, {896.0, 20.0}, {897.0, 7.0}, {898.0, 3.6}, {899.0, 2.5}, {900.0, 4.0},
    {901.0, 10.0}, {902.0, 16.0}, {903.0, 104.0}, {904.0, 29.0}, {905.0, 29.0},
    {906.0, 170.0}, {907.0, 35.0}, {908.0, 7.5}, {910.0, 10.0}, {911.0, 117.0}, {913.0, 58.0}, {917.0, 3.9}, {918.0, 3.9}, {919.0, 1.9}, {920.0, 0.8}, {921.0, 0.48}, {922.0, 0.8}, {923.0, 1.64}, {924.0, 3.75}, {925.0, 5.3}, {926.0, 14.0}, {927.0, 28.0}, {928.0, 32.0}, {929.0, 30.0}, {930.0, 35.6}, {932.0, 27.8}, {934.0, 27.8}, {935.0, 40.0} }
M_K.end_face = 0.85
M_K.end_fill = 1.0
M_K.SLANT_K = { {802.0, 110.0}, {806.0, 120.0}, {824.0, 140.0}, {840.0, 150.0}, {859.0, 190.0}, {862.0, 160.0}, {868.0, 55.0}, {871.0, 130.0}, {878.0, 170.0}, {884.0, 90.0}, {888.0, 50.0}, {892.0, 50.0}, {896.0, 40.0}, {900.0, 32.0}, {901.0, 30.0}, {902.0, 24.0},
    {903.0, 110.0}, {904.0, 25.0}, {905.0, 24.0}, {906.0, 154.0}, {907.0, 32.0},
    {908.0, 49.0}, {909.0, 74.0}, {910.0, 112.0}, {911.0, 56.0}, {918.0, 40.0}, {920.0, 26.0}, {925.0, 28.0}, {930.0, 28.0}, {940.0, 28.0} }
function M_K.omega(u, p)
    local cu, cp = math.cos(math.rad(u * 0.5)), math.cos(math.rad(p * 0.5))
    return 2.0 * math.pi * ((1.0 - cp) + (cp - cu) * 0.5)
end
M_K.gloss = 420.0
local function m_floor_fix(fi)
    fi = math.max(fi, 846.0)
    local f0 = math.max(802, math.min(937, math.floor(fi)))
    local f1 = math.min(937, f0 + 1)
    local u = math.max(0.0, math.min(1.0, fi - f0))
    return (M_FLOOR_FIX[f0] or 0.0) * (1.0 - u) + (M_FLOOR_FIX[f1] or 0.0) * u
end
local M_HEADW = { [802] = {2.039, 0.100, 6.213}, [803] = {2.036, 0.100, 6.204}, [804] = {2.032, 0.101, 6.195}, [805] = {2.021, 0.101, 6.183}, [806] = {2.008, 0.100, 6.169}, [807] = {1.993, 0.100, 6.156}, [808] = {1.971, 0.100, 6.146}, [809] = {1.944, 0.101, 6.138}, [810] = {1.922, 0.101, 6.132}, [811] = {1.907, 0.101, 6.127}, [812] = {1.895, 0.101, 6.123}, [813] = {1.889, 0.101, 6.121}, [814] = {1.892, 0.101, 6.121}, [815] = {1.898, 0.101, 6.122}, [816] = {1.906, 0.100, 6.123}, [817] = {1.914, 0.100, 6.124}, [818] = {1.924, 0.099, 6.125}, [819] = {1.937, 0.099, 6.127}, [820] = {1.950, 0.098, 6.129}, [821] = {1.961, 0.097, 6.132}, [822] = {1.969, 0.097, 6.134}, [823] = {1.973, 0.098, 6.137}, [824] = {1.977, 0.099, 6.140}, [825] = {1.986, 0.099, 6.143}, [826] = {1.998, 0.099, 6.146}, [827] = {2.010, 0.099, 6.149}, [828] = {2.020, 0.100, 6.152}, [829] = {2.025, 0.100, 6.154}, [830] = {2.026, 0.100, 6.157}, [831] = {2.027, 0.101, 6.158}, [832] = {2.027, 0.101, 6.160}, [833] = {2.028, 0.102, 6.162}, [834] = {2.028, 0.102, 6.164}, [835] = {2.029, 0.103, 6.166}, [836] = {2.032, 0.103, 6.168}, [837] = {2.036, 0.104, 6.171}, [838] = {2.040, 0.104, 6.174}, [839] = {2.043, 0.105, 6.178}, [840] = {2.043, 0.105, 6.182}, [841] = {2.044, 0.105, 6.188}, [842] = {2.044, 0.106, 6.194}, [843] = {2.044, 0.106, 6.198}, [844] = {2.046, 0.106, 6.201}, [845] = {2.047, 0.115, 6.198}, [846] = {2.047, 0.125, 6.195}, [847] = {2.048, 0.135, 6.192}, [848] = {2.048, 0.147, 6.187}, [849] = {2.048, 0.159, 6.182}, [850] = {2.048, 0.173, 6.185}, [851] = {2.049, 0.187, 6.187}, [852] = {2.047, 0.213, 6.187}, [853] = {2.045, 0.240, 6.186}, [854] = {2.044, 0.266, 6.186}, [855] = {2.042, 0.293, 6.185}, [856] = {2.036, 0.297, 6.188}, [857] = {2.031, 0.302, 6.191}, [858] = {2.026, 0.297, 6.189}, [859] = {2.022, 0.292, 6.187}, [860] = {2.013, 0.293, 6.188}, [861] = {2.008, 0.301, 6.190}, [862] = {2.037, 0.291, 6.191}, [863] = {2.066, 0.282, 6.191}, [864] = {2.095, 0.273, 6.191}, [865] = {2.129, 0.269, 6.190}, [866] = {2.163, 0.265, 6.189}, [867] = {2.198, 0.263, 6.184}, [868] = {2.234, 0.260, 6.179}, [869] = {2.265, 0.248, 6.167}, [870] = {2.288, 0.233, 6.161}, [871] = {2.311, 0.220, 6.156}, [872] = {2.333, 0.207, 6.152}, [873] = {2.356, 0.194, 6.147}, [874] = {2.378, 0.182, 6.142}, [875] = {2.400, 0.169, 6.137}, [876] = {2.423, 0.156, 6.129}, [877] = {2.445, 0.144, 6.120}, [878] = {2.468, 0.132, 6.111}, [879] = {2.464, 0.125, 6.108}, [880] = {2.460, 0.118, 6.105}, [881] = {2.457, 0.112, 6.102}, [882] = {2.482, 0.131, 6.087}, [883] = {2.508, 0.151, 6.071}, [884] = {2.532, 0.171, 6.056}, [885] = {2.552, 0.168, 6.042}, [886] = {2.572, 0.166, 6.028}, [887] = {2.592, 0.164, 6.015}, [888] = {2.611, 0.162, 6.000}, [889] = {2.546, 0.208, 6.004}, [890] = {2.480, 0.253, 6.007}, [891] = {2.414, 0.299, 6.009}, [892] = {2.347, 0.344, 6.012}, [893] = {2.365, 0.339, 6.009}, [894] = {2.382, 0.334, 6.007}, [895] = {2.399, 0.329, 6.004}, [896] = {2.416, 0.324, 6.002}, [897] = {2.336, 0.360, 5.997}, [898] = {2.255, 0.396, 5.993}, [899] = {2.175, 0.432, 5.988}, [900] = {2.094, 0.468, 5.984}, [901] = {2.014, 0.504, 5.979}, [902] = {1.933, 0.540, 5.974}, [903] = {1.852, 0.576, 5.969}, [904] = {1.771, 0.612, 5.964}, [905] = {1.790, 0.612, 5.965}, [906] = {1.809, 0.611, 5.967}, [907] = {1.828, 0.611, 5.968}, [908] = {1.847, 0.610, 5.970}, [909] = {1.865, 0.609, 5.971}, [910] = {1.884, 0.608, 5.972}, [911] = {1.902, 0.607, 5.973}, [912] = {1.921, 0.607, 5.975}, [913] = {1.921, 0.607, 5.975}, [914] = {1.898, 0.612, 5.991}, [915] = {1.875, 0.617, 6.011}, [916] = {1.849, 0.625, 6.028}, [917] = {1.823, 0.633, 6.046}, [918] = {1.795, 0.643, 6.068}, [919] = {1.795, 0.656, 6.044}, [920] = {1.795, 0.659, 6.045}, [921] = {1.795, 0.646, 6.040}, [922] = {1.795, 0.668, 6.051}, [923] = {1.795, 0.683, 6.057}, [924] = {1.795, 0.685, 6.064}, [925] = {1.795, 0.680, 6.064}, [926] = {1.795, 0.675, 6.065}, [927] = {1.795, 0.670, 6.047}, [928] = {1.795, 0.663, 6.033}, [929] = {1.795, 0.659, 6.027}, [930] = {1.795, 0.656, 6.021}, [931] = {1.795, 0.641, 6.009}, [932] = {1.795, 0.648, 6.026}, [933] = {1.795, 0.656, 6.036}, [934] = {1.795, 0.656, 6.032}, [935] = {1.795, 0.656, 6.029}, [936] = {1.795, 0.656, 6.021}, [937] = {1.795, 0.656, 6.021}, [938] = {1.795, 0.656, 6.021}, [939] = {1.795, 0.656, 6.021} }
local function m_headw(fi)
    local f0 = math.max(802, math.min(939, math.floor(fi)))
    local f1 = math.min(939, f0 + 1)
    local u = math.max(0.0, math.min(1.0, fi - f0))
    local a, b = M_HEADW[f0], M_HEADW[f1]
    return a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u, a[3] + (b[3] - a[3]) * u
end
local M_JAMB_FIX = { [846] = 2.16, [847] = 2.15, [848] = 2.10, [849] = 2.10, [850] = 1.87, [851] = 2.04, [852] = 2.15, [853] = 2.03, [854] = 1.98, [855] = 2.03, [856] = 1.85, [857] = 1.44, [858] = 1.23, [859] = 1.23, [860] = 1.24, [861] = 1.46, [862] = 1.46, [863] = 0.85, [864] = 0.61, [865] = 0.50, [866] = 0.38, [867] = 0.38, [868] = 0.17, [869] = 0.10, [870] = 0.07, [871] = 0.23, [872] = 1.00, [873] = 1.24, [874] = 2.27, [875] = 3.22, [876] = 4.00, [877] = 4.00, [878] = 4.00, [879] = 3.75, [880] = 2.90, [881] = 2.55, [882] = 1.52, [883] = 2.44, [884] = 3.23, [885] = 3.32, [886] = 2.13, [887] = 1.29, [888] = 0.68, [889] = 0.52, [890] = -0.08, [891] = -0.09, [892] = -0.75, [893] = -1.07, [894] = -0.27, [895] = 0.08, [896] = 0.39, [897] = 0.50, [898] = -0.68, [899] = -4.00, [900] = -4.00, [901] = -4.00, [902] = -4.00, [903] = -4.00, [904] = -4.00, [905] = -4.00, [906] = -4.00, [907] = -3.95, [908] = 2.66, [909] = 2.90, [910] = 2.07, [911] = -4.00, [912] = -0.29, [913] = -2.32, [914] = 0.68, [915] = 2.57, [916] = 3.98, [917] = 5.03, [918] = 2.56, [919] = 0.98, [920] = 1.83, [921] = 1.63, [922] = 1.32, [923] = 1.62, [924] = 1.87, [925] = 2.45, [926] = 2.77, [927] = 3.03, [928] = 2.57, [929] = 2.07, [930] = 2.22, [931] = 8.35, [932] = 2.01, [933] = 8.54, [934] = 8.85, [935] = 4.18, [936] = 4.07, [937] = 3.27 }
local function m_jamb_fix(fi)
    fi = math.max(fi, 846.0)
    local f0 = math.max(802, math.min(937, math.floor(fi)))
    local f1 = math.min(937, f0 + 1)
    local u = math.max(0.0, math.min(1.0, fi - f0))
    return (M_JAMB_FIX[f0] or 0.0) * (1.0 - u) + (M_JAMB_FIX[f1] or 0.0) * u
end
local M_COOL_FIX = { [846] = 1.08, [847] = 0.60, [848] = 0.35, [849] = 0.35, [850] = 0.30, [851] = 0.31, [852] = 0.36, [853] = 0.32, [854] = 0.36, [855] = 0.41, [856] = 0.41, [857] = 0.40, [858] = 0.17, [859] = 0.01, [860] = 0.07, [861] = 0.01, [862] = 0.01, [863] = 1.20, [864] = 0.62, [865] = 0.53, [866] = 0.46, [867] = 0.46, [868] = 0.38, [869] = 0.25, [870] = 0.23, [871] = 0.12, [872] = 0.42, [873] = 0.42, [874] = 0.33, [875] = 0.33, [876] = 0.13, [877] = 0.12, [878] = 0.18, [879] = 0.47, [880] = 0.49, [881] = 0.44, [882] = 0.08, [883] = 0.02, [884] = 0.05, [885] = -0.00, [886] = -0.01, [887] = 0.06, [888] = 0.13, [889] = 0.19, [890] = 0.42, [891] = 0.20, [892] = 0.17, [893] = -0.04, [894] = 0.07, [895] = 0.19, [896] = 0.27, [897] = 0.04, [898] = -0.27, [899] = -0.26, [900] = -0.02, [901] = 0.36, [902] = 0.45, [903] = -0.14, [904] = 0.76, [905] = 0.76, [906] = -0.40, [907] = -0.17, [908] = 1.20, [909] = 1.20, [910] = 1.20, [911] = -0.40, [912] = 0.15, [913] = -0.44, [914] = 1.20, [915] = 1.20, [916] = 1.20, [917] = 1.20, [918] = -0.17, [919] = 1.20, [920] = 1.20, [921] = 1.20, [922] = 1.20, [923] = 1.20, [924] = 1.20, [925] = 0.07, [926] = -0.10, [927] = -0.24, [928] = -0.15, [929] = 0.16, [930] = -0.03, [931] = 1.20, [932] = 1.20, [933] = 1.20, [934] = 1.20, [935] = -0.40, [936] = 1.20, [937] = -0.29 }
local M_LIFT_FIX = { [846] = -0.30, [847] = -0.30, [848] = -0.30, [849] = -0.30, [850] = -0.30, [851] = -0.32, [852] = -0.29, [853] = -0.26, [854] = -0.28, [855] = -0.25, [856] = -0.21, [857] = -0.14, [858] = -0.06, [859] = 0.03, [860] = 0.04, [861] = 0.19, [862] = 0.19, [863] = -0.39, [864] = -0.39, [865] = -0.39, [866] = -0.43, [867] = -0.43, [868] = -0.40, [869] = -0.08, [870] = -0.07, [871] = -0.04, [872] = -0.25, [873] = -0.27, [874] = -0.26, [875] = -0.28, [876] = -0.17, [877] = -0.15, [878] = -0.29, [879] = -0.41, [880] = -0.45, [881] = -0.47, [882] = -0.52, [883] = -0.51, [884] = -0.49, [885] = -0.49, [886] = -0.52, [887] = -0.53, [888] = -0.57, [889] = -0.61, [890] = -0.81, [891] = -0.66, [892] = -0.65, [893] = -0.62, [894] = -0.55, [895] = -0.61, [896] = -0.64, [897] = -0.67, [898] = -0.58, [899] = -0.41, [900] = -0.29, [901] = -0.20, [902] = -0.11, [903] = -0.08, [904] = -0.02, [905] = -0.02, [906] = -0.20, [907] = -0.04, [908] = -0.04, [909] = -0.03, [910] = -0.12, [911] = -0.13, [912] = 0.10, [913] = 0.09, [914] = -0.27, [915] = -0.27, [916] = -0.19, [917] = -0.20, [918] = 0.17, [919] = 0.18, [920] = 0.21, [921] = 0.24, [922] = 0.21, [923] = 0.26, [924] = 0.28, [925] = 0.65, [926] = 0.73, [927] = 0.82, [928] = 0.93, [929] = 0.97, [930] = 0.93, [931] = 0.64, [932] = 0.84, [933] = 0.24, [934] = 0.03, [935] = 1.51, [936] = -1.18, [937] = -1.31 }
local M_WALL_FIX = { [898] = 3.00, [899] = 2.00, [900] = 3.00, [901] = 2.98, [902] = 2.93, [903] = 3.00, [904] = 3.00, [905] = 3.00, [906] = 2.04, [907] = 3.00, [908] = 3.00, [909] = 3.00, [910] = 3.00, [911] = 3.00, [912] = 4.06, [913] = 4.60, [914] = 4.56, [915] = 5.06, [916] = 5.55, [917] = 5.75, [918] = 6.07, [919] = 5.17, [920] = 5.52, [921] = 5.28, [922] = 5.38, [923] = 5.69, [924] = 6.06, [925] = 6.07, [926] = 6.49, [927] = 7.08, [928] = 6.91, [929] = 6.55, [930] = 6.41, [931] = 6.56, [932] = 6.46, [933] = 6.40, [934] = 6.42, [935] = 6.93, [936] = 6.84, [937] = 7.67 }
local M_SKR_FIX = { [846] = 0.45, [847] = 0.45, [848] = 0.45, [849] = 0.45, [850] = 0.45, [851] = 0.45, [852] = 0.45, [853] = 0.45, [854] = 0.45, [855] = 0.45, [856] = 0.41, [857] = 0.34, [858] = 0.11, [859] = 0.02, [860] = 0.03, [861] = 0.45, [862] = 0.45, [863] = 0.45, [864] = 0.33, [865] = 0.24, [866] = 0.21, [867] = 0.21, [868] = 0.07, [869] = 0.03, [870] = 0.04, [871] = 0.01, [872] = 0.07, [873] = 0.06, [874] = -0.03, [875] = -0.09, [876] = -0.24, [877] = -0.21, [878] = -0.19, [879] = -0.06, [880] = -0.04, [881] = -0.02, [882] = -0.04, [883] = 0.04, [884] = 0.10, [885] = 0.11, [886] = 0.01, [887] = -0.11, [888] = -0.09, [889] = -0.01, [890] = 0.19, [891] = -0.04, [892] = 0.01, [893] = -0.15, [894] = 0.19, [895] = 0.44, [896] = 0.45, [897] = 0.45, [898] = 0.03, [899] = 0.02, [900] = 0.19, [901] = 0.37, [902] = 0.27, [903] = -0.31, [904] = 0.13, [905] = 0.13, [906] = -0.36, [907] = 0.06, [908] = 0.45, [909] = 0.45, [910] = 0.45, [911] = -0.24, [912] = -0.24 }
local M_SKB_FIX = { [846] = -0.60, [847] = -0.60, [848] = -0.60, [849] = -0.60, [850] = -0.60, [851] = -0.60, [852] = -0.60, [853] = -0.60, [854] = -0.60, [855] = -0.60, [856] = -0.59, [857] = -0.45, [858] = -0.28, [859] = -0.05, [860] = -0.09, [861] = 0.00, [862] = 0.00, [863] = 0.02, [864] = -0.04, [865] = 0.00, [866] = 0.08, [867] = 0.08, [868] = 0.07, [869] = -0.41, [870] = -0.40, [871] = -0.21, [872] = -0.25, [873] = -0.21, [874] = -0.04, [875] = 0.13, [876] = 0.30, [877] = 0.30, [878] = 0.30, [879] = 0.29, [880] = 0.23, [881] = 0.14, [882] = -0.21, [883] = -0.25, [884] = -0.28, [885] = -0.23, [886] = -0.29, [887] = -0.31, [888] = -0.16, [889] = -0.32, [890] = -0.37, [891] = -0.22, [892] = -0.22, [893] = -0.19, [894] = -0.55, [895] = -0.60, [896] = -0.60, [897] = -0.60, [898] = -0.17, [899] = -0.24, [900] = -0.50, [901] = -0.60, [902] = -0.59, [903] = -0.60, [904] = -0.45, [905] = -0.45, [906] = -0.14, [907] = -0.60, [908] = -0.57, [909] = -0.60, [910] = -0.60, [911] = -0.37, [912] = -0.37 }
local M_FLICK = { [863] = -5.0, [864] = -5.0, [865] = -5.0, [866] = -5.0, [867] = -5.0, [868] = -5.0, [890] = -5.0, [895] = 0.6, [896] = 1.2, [897] = 1.8, [898] = 2.4, [899] = 2.5, [900] = 2.5, [901] = 2.5, [902] = 2.5, [903] = 2.5, [904] = 2.5, [905] = 2.5, [906] = 2.5, [907] = 2.5, [908] = 2.5, [909] = 2.5, [910] = 2.5, [911] = 2.5, [912] = -5.0, [913] = 2.5, [914] = -5.0, [915] = -5.0, [916] = -5.0, [917] = -5.0, [918] = 2.5, [919] = 2.5, [920] = 2.5, [921] = 2.5, [922] = 2.5, [923] = 2.5, [924] = 2.5, [925] = 2.5, [926] = 2.5, [927] = 2.5, [928] = 2.5, [929] = 2.5, [930] = 2.5, [931] = -5.0, [932] = 2.5, [933] = -5.0, [934] = -5.0, [935] = 2.5, [936] = 0.0, [937] = 2.5, [938] = -5.0, [939] = -5.0 }
local function m_tab(t, fi)
    fi = math.max(fi, 846.0)
    local f0 = math.max(802, math.min(937, math.floor(fi)))
    local f1 = math.min(937, f0 + 1)
    local u = math.max(0.0, math.min(1.0, fi - f0))
    return (t[f0] or 0.0) * (1.0 - u) + (t[f1] or 0.0) * u
end
M_K.FIT = {
    room = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.00, [857] = 0.00, [858] = 0.00, [859] = 0.00, [860] = 0.00, [861] = 0.00, [862] = 0.00, [863] = 0.00, [864] = -0.25, [865] = -0.09, [866] = 0.04, [867] = 0.25, [868] = -0.05, [869] = -1.26, [870] = -1.56, [871] = -0.93, [872] = -1.01, [873] = -0.58, [874] = -0.10, [875] = 0.05, [876] = 1.39, [877] = 1.73, [878] = 2.88, [879] = 2.70, [880] = 2.08, [881] = 1.73, [882] = 0.68, [883] = 1.08, [884] = 1.50, [885] = 2.20, [886] = 2.41, [887] = 2.10, [888] = 1.57, [889] = 0.93, [890] = 0.95, [891] = 0.00, [892] = 0.00, [893] = 0.00, [894] = 0.00, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    front = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.00, [857] = 0.00, [858] = 0.00, [859] = 0.00, [860] = 0.00, [861] = 0.00, [862] = 0.00, [863] = 0.00, [864] = -7.00, [865] = -7.00, [866] = -7.00, [867] = -7.00, [868] = -7.00, [869] = 0.18, [870] = 2.02, [871] = 0.73, [872] = 0.84, [873] = 1.25, [874] = 2.10, [875] = 3.32, [876] = 4.82, [877] = 4.66, [878] = 4.32, [879] = 3.34, [880] = 2.55, [881] = 2.47, [882] = 1.46, [883] = 1.86, [884] = 2.60, [885] = 2.40, [886] = 1.64, [887] = 0.80, [888] = -0.60, [889] = -2.07, [890] = -9.00, [891] = 0.00, [892] = 0.00, [893] = 0.00, [894] = 0.00, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    skin = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.68, [857] = 0.47, [858] = 0.54, [859] = 0.49, [860] = 0.33, [861] = 0.25, [862] = 0.26, [863] = -0.11, [864] = 0.16, [865] = 0.13, [866] = 0.15, [867] = 0.15, [868] = -0.10, [869] = -1.48, [870] = -1.50, [871] = -0.80, [872] = -0.74, [873] = -0.60, [874] = -0.49, [875] = -0.56, [876] = -0.66, [877] = -0.58, [878] = -0.35, [879] = -0.68, [880] = -0.54, [881] = -0.14, [882] = -0.43, [883] = -0.30, [884] = -0.25, [885] = -0.06, [886] = -0.13, [887] = 0.30, [888] = 0.40, [889] = 0.45, [890] = 0.43, [891] = 0.70, [892] = 0.39, [893] = 0.16, [894] = 0.10, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    near = { [845] = 0.40, [846] = 0.40, [847] = 0.40, [848] = 0.40, [849] = 0.40, [850] = 0.40, [851] = 0.40, [852] = 0.40, [853] = 0.40, [854] = 0.40, [855] = 0.40, [856] = 0.71, [857] = 0.80, [858] = 0.75, [859] = 0.43, [860] = 0.37, [861] = 0.05, [862] = -0.09, [863] = -0.47, [864] = -0.58, [865] = -0.36, [866] = -0.24, [867] = -0.22, [868] = -0.17, [869] = -1.50, [870] = -1.50, [871] = -1.50, [872] = -0.97, [873] = -0.70, [874] = -0.37, [875] = 0.04, [876] = 0.53, [877] = 0.80, [878] = 1.10, [879] = 1.10, [880] = 1.10, [881] = 1.03, [882] = 0.54, [883] = 0.63, [884] = 1.28, [885] = 1.06, [886] = 0.66, [887] = 0.80, [888] = 0.34, [889] = 0.42, [890] = 0.10, [891] = 0.10, [892] = 0.10, [893] = -0.23, [894] = 0.04, [895] = 0.00, [896] = 0.30, [897] = 0.30, [898] = 0.30, [899] = 0.30, [900] = 0.30, [901] = 0.30, [902] = 0.30, [903] = 0.30, [904] = 0.30, [905] = 0.30, [906] = 0.30, [907] = 0.30, [908] = 0.30, [909] = 0.30, [910] = 0.30, [911] = 0.30, [912] = 0.30, [913] = 0.30, [914] = 0.30, [915] = 0.30, [916] = 0.30, [917] = 0.30, [918] = 0.30, [919] = 0.30, [920] = 0.30, [921] = 0.30, [922] = 0.30, [923] = 0.30, [924] = 0.30, [925] = 0.30, [926] = 0.30, [927] = 0.30, [928] = 0.30, [929] = 0.30, [930] = 0.30, [931] = 0.30, [932] = 0.30, [933] = 0.30, [934] = 0.30, [935] = 0.30, [936] = 0.30, [937] = 0.30 },
    far = { [845] = -1.50, [846] = -1.50, [847] = -1.50, [848] = -1.50, [849] = -1.50, [850] = -1.50, [851] = -1.50, [852] = -1.50, [853] = -1.50, [854] = -1.50, [855] = -1.50, [856] = -0.95, [857] = -1.64, [858] = -1.72, [859] = -2.02, [860] = -1.92, [861] = -1.98, [862] = -2.00, [863] = -2.24, [864] = -2.41, [865] = -2.45, [866] = -2.40, [867] = -2.82, [868] = -3.20, [869] = -4.44, [870] = -4.42, [871] = -3.61, [872] = -2.78, [873] = -2.34, [874] = -2.02, [875] = -1.88, [876] = -2.47, [877] = -2.78, [878] = -1.66, [879] = 0.47, [880] = 0.99, [881] = 0.05, [882] = -2.01, [883] = -1.48, [884] = -1.41, [885] = -1.42, [886] = -1.36, [887] = -0.56, [888] = 0.51, [889] = -0.73, [890] = -0.46, [891] = -1.00, [892] = -1.02, [893] = -1.57, [894] = -1.35, [895] = 0.00, [896] = -1.40, [897] = -1.40, [898] = -1.40, [899] = -1.40, [900] = -1.40, [901] = -1.40, [902] = -1.40, [903] = -1.40, [904] = -1.40, [905] = -1.40, [906] = -1.40, [907] = -1.40, [908] = -1.40, [909] = -1.40, [910] = -1.40, [911] = -1.40, [912] = -1.40, [913] = -1.40, [914] = -1.40, [915] = -1.40, [916] = -1.40, [917] = -1.40, [918] = -1.40, [919] = -1.40, [920] = -1.40, [921] = -1.40, [922] = -1.40, [923] = -1.40, [924] = -1.40, [925] = -1.40, [926] = -1.40, [927] = -1.40, [928] = -1.40, [929] = -1.40, [930] = -1.40, [931] = -1.40, [932] = -1.40, [933] = -1.40, [934] = -1.40, [935] = -1.40, [936] = -1.40, [937] = -1.40 },
    hand_near = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.89, [857] = 0.75, [858] = 0.58, [859] = 0.42, [860] = 0.34, [861] = 0.26, [862] = 0.36, [863] = -0.09, [864] = -0.03, [865] = 0.00, [866] = -0.03, [867] = 0.18, [868] = 0.29, [869] = -1.27, [870] = -1.25, [871] = -1.01, [872] = -0.32, [873] = -0.17, [874] = -0.12, [875] = -0.22, [876] = 0.02, [877] = 0.20, [878] = 0.11, [879] = -0.12, [880] = 0.02, [881] = 0.06, [882] = -0.06, [883] = 0.06, [884] = 0.25, [885] = 0.31, [886] = 0.77, [887] = 0.97, [888] = 0.58, [889] = 0.17, [890] = 0.41, [891] = 0.60, [892] = 0.23, [893] = 0.05, [894] = 0.10, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    hand_far = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 1.20, [857] = 0.17, [858] = 0.25, [859] = 0.16, [860] = 0.09, [861] = 0.09, [862] = -0.07, [863] = -0.06, [864] = -0.40, [865] = -0.47, [866] = -0.51, [867] = -0.32, [868] = -0.59, [869] = -1.89, [870] = -2.06, [871] = -1.72, [872] = -2.80, [873] = -2.63, [874] = -3.00, [875] = -3.00, [876] = -2.37, [877] = -2.05, [878] = -2.28, [879] = -2.24, [880] = -2.74, [881] = -3.00, [882] = -3.00, [883] = -1.52, [884] = -1.86, [885] = -1.70, [886] = -1.42, [887] = -0.14, [888] = 0.74, [889] = -0.01, [890] = 0.11, [891] = 0.84, [892] = 0.42, [893] = 0.27, [894] = 0.69, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    hair = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.83, [857] = 1.49, [858] = 0.58, [859] = 0.02, [860] = 0.35, [861] = 0.40, [862] = 0.98, [863] = -0.23, [864] = 0.99, [865] = 0.45, [866] = 0.67, [867] = 0.60, [868] = -0.53, [869] = 0.37, [870] = 0.28, [871] = 0.74, [872] = 1.42, [873] = 2.00, [874] = 2.00, [875] = 2.00, [876] = 2.00, [877] = 2.00, [878] = 2.00, [879] = 2.00, [880] = 2.00, [881] = 2.00, [882] = 1.69, [883] = 1.77, [884] = 2.00, [885] = 1.31, [886] = 1.00, [887] = 1.01, [888] = 0.92, [889] = 0.79, [890] = 0.45, [891] = 1.65, [892] = 1.00, [893] = 0.81, [894] = 0.49, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    skr = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.06, [857] = -0.01, [858] = -0.04, [859] = 0.05, [860] = 0.41, [861] = 0.10, [862] = 0.33, [863] = 0.41, [864] = 0.14, [865] = 0.13, [866] = -0.06, [867] = -0.12, [868] = -0.01, [869] = -0.64, [870] = 0.80, [871] = -0.31, [872] = -0.07, [873] = -0.09, [874] = -0.05, [875] = 0.15, [876] = 0.18, [877] = 0.28, [878] = 0.47, [879] = 0.07, [880] = 0.09, [881] = 0.09, [882] = -0.20, [883] = -0.27, [884] = -0.09, [885] = -0.01, [886] = -0.09, [887] = -0.05, [888] = -0.14, [889] = -0.20, [890] = -0.11, [891] = -0.10, [892] = -0.19, [893] = -0.15, [894] = -0.14, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    skb = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = -0.58, [857] = -0.80, [858] = -0.44, [859] = -0.48, [860] = -0.29, [861] = -0.27, [862] = -0.23, [863] = -0.80, [864] = -0.80, [865] = -0.80, [866] = -0.80, [867] = -0.80, [868] = -0.80, [869] = -0.09, [870] = -0.08, [871] = 0.06, [872] = -0.15, [873] = 0.02, [874] = 0.06, [875] = -0.26, [876] = -0.23, [877] = -0.34, [878] = -0.44, [879] = -0.48, [880] = -0.45, [881] = -0.28, [882] = 0.40, [883] = 0.42, [884] = 0.28, [885] = -0.12, [886] = -0.23, [887] = -0.36, [888] = -0.36, [889] = -0.09, [890] = -0.80, [891] = -0.27, [892] = -0.06, [893] = -0.04, [894] = -0.56, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    ar = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = 0.15, [857] = 0.27, [858] = 0.22, [859] = 0.19, [860] = 0.36, [861] = -0.01, [862] = 0.05, [863] = 0.67, [864] = 0.59, [865] = 0.59, [866] = 0.56, [867] = 0.54, [868] = 0.64, [869] = 0.27, [870] = 0.50, [871] = 0.50, [872] = 0.50, [873] = 0.50, [874] = 0.50, [875] = 0.50, [876] = 0.50, [877] = 0.50, [878] = 0.50, [879] = 0.50, [880] = 0.50, [881] = 0.50, [882] = 0.31, [883] = 0.18, [884] = 0.32, [885] = 0.37, [886] = 0.45, [887] = 0.50, [888] = 0.41, [889] = 0.19, [890] = 0.40, [891] = 0.17, [892] = 0.08, [893] = 0.12, [894] = 0.20, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    ab = { [845] = 0.00, [846] = 0.00, [847] = 0.00, [848] = 0.00, [849] = 0.00, [850] = 0.00, [851] = 0.00, [852] = 0.00, [853] = 0.00, [854] = 0.00, [855] = 0.00, [856] = -0.36, [857] = -0.63, [858] = -0.34, [859] = -0.33, [860] = -0.35, [861] = -0.28, [862] = -0.25, [863] = -0.80, [864] = -0.80, [865] = -0.80, [866] = -0.80, [867] = -0.80, [868] = -0.80, [869] = -0.00, [870] = -0.12, [871] = 0.15, [872] = -0.38, [873] = -0.25, [874] = -0.26, [875] = -0.59, [876] = -0.80, [877] = -0.80, [878] = -0.80, [879] = -0.80, [880] = -0.80, [881] = -0.73, [882] = -0.05, [883] = 0.10, [884] = -0.05, [885] = -0.49, [886] = -0.48, [887] = -0.67, [888] = -0.60, [889] = -0.46, [890] = -0.40, [891] = -0.45, [892] = -0.39, [893] = -0.34, [894] = -0.66, [895] = 0.00, [896] = 0.00, [897] = 0.00, [898] = 0.00, [899] = 0.00, [900] = 0.00, [901] = 0.00, [902] = 0.00, [903] = 0.00, [904] = 0.00, [905] = 0.00, [906] = 0.00, [907] = 0.00, [908] = 0.00, [909] = 0.00, [910] = 0.00, [911] = 0.00, [912] = 0.00, [913] = 0.00, [914] = 0.00, [915] = 0.00, [916] = 0.00, [917] = 0.00, [918] = 0.00, [919] = 0.00, [920] = 0.00, [921] = 0.00, [922] = 0.00, [923] = 0.00, [924] = 0.00, [925] = 0.00, [926] = 0.00, [927] = 0.00, [928] = 0.00, [929] = 0.00, [930] = 0.00, [931] = 0.00, [932] = 0.00, [933] = 0.00, [934] = 0.00, [935] = 0.00, [936] = 0.00, [937] = 0.00 },
    leaf = { [863] = 0.40, [864] = 0.14, [865] = 0.57, [866] = 1.04, [867] = 1.52, [868] = 1.31, [869] = 0.12, [870] = 0.51, [871] = -0.21, [872] = -0.61, [873] = -0.26, [874] = -0.26, [875] = -0.09, [876] = 0.47, [877] = 0.27, [878] = -0.11, [879] = -0.74, [880] = -0.58, [881] = -0.18, [882] = 0.14, [883] = -0.82, [884] = -0.56, [885] = -0.78, [886] = -0.91, [887] = -0.90, [888] = -1.08, [889] = -1.10, [890] = -0.72, [891] = -0.90, [892] = -0.55, [893] = -0.40, [894] = -0.10, [895] = 0.00 },
    lr = { [868] = 0.00, [869] = -0.14, [870] = 0.56, [871] = -0.01, [872] = 0.00, [873] = -0.05, [874] = -0.08, [875] = 0.04, [876] = -0.10, [877] = 0.02, [878] = 0.24, [879] = -0.07, [880] = -0.05, [881] = -0.07, [882] = -0.28, [883] = -0.19, [884] = 0.02, [885] = 0.07, [886] = -0.08, [887] = -0.10, [888] = -0.09, [889] = -0.05, [890] = 0.00 },
    lb = { [868] = 0.00, [869] = 0.26, [870] = 0.20, [871] = 0.49, [872] = 0.29, [873] = 0.46, [874] = 0.56, [875] = 0.50, [876] = 0.59, [877] = 0.51, [878] = 0.39, [879] = 0.51, [880] = 0.48, [881] = 0.48, [882] = 0.63, [883] = 0.47, [884] = 0.14, [885] = -0.17, [886] = -0.11, [887] = -0.30, [888] = -0.09, [889] = -0.17, [890] = 0.00 },
    jamb = { [868] = 0.00, [869] = 0.23, [870] = -0.16, [871] = -0.24, [872] = 0.06, [873] = 0.12, [874] = -0.02, [875] = 0.12, [876] = 0.57, [877] = 1.13, [878] = 1.30, [879] = 0.79, [880] = 0.77, [881] = 0.82, [882] = 0.70, [883] = 0.48, [884] = 0.62, [885] = 0.82, [886] = 0.98, [887] = 0.90, [888] = 0.69, [889] = 0.69, [890] = 0.75, [891] = 0.70, [892] = 0.75, [893] = 0.60, [894] = 0.30, [895] = 0.00 },
}
M_K.LOW = { x = 1.42, y = 0.24, z = 6.06, cone = 72.0, core = 46.0 }
M_K.BOARDS = { lm = 1200.0, ax = 1.72, az = 6.24, outer = 122.0, inner = 99.0,
    x = {{870, 1.94}, {874, 2.22}, {878, 2.45}, {882, 2.51}, {886, 2.63}},
    y = {{869, 0.86}, {874, 0.90}, {878, 0.87}, {882, 0.90}, {886, 0.98}},
    z = {{869, 6.17}, {874, 6.14}, {878, 6.11}, {882, 6.08}, {886, 6.03}} }
M_K.fit = function(n) return 2.0 ^ m_tab(M_K.FIT[n] or {}, M_K.ft) end
local M_EV_FIX = { [802] = 1.53, [803] = 1.53, [804] = 0.59, [805] = -2.04, [806] = -2.04, [807] = -2.03, [808] = -2.53, [809] = -2.49, [810] = -2.24, [811] = -2.24, [812] = -2.16, [813] = -2.16, [814] = -1.46, [815] = -3.27, [816] = -3.27, [817] = -3.24, [818] = -3.17, [819] = -3.09, [820] = -3.03, [821] = -2.96, [822] = -2.96, [823] = 0.06, [824] = 1.37, [825] = -0.18, [826] = -0.18, [827] = -0.41, [828] = -0.39, [829] = -0.14, [830] = 0.42, [831] = 0.42, [832] = -1.19, [833] = 0.11, [834] = 0.09, [835] = 0.04, [836] = 0.07, [837] = 0.14, [838] = 0.14, [839] = 0.24, [840] = 0.30, [841] = 0.30, [842] = 0.38, [843] = 0.45, [844] = 0.45, [845] = 0.52, [846] = -2.92, [847] = -3.02, [848] = -3.10, [849] = -3.10, [850] = -3.13, [851] = -3.43, [852] = -3.60, [853] = -3.77, [854] = -3.81, [855] = -3.91, [856] = -3.96, [857] = -3.59, [858] = -2.88, [859] = -0.97, [860] = -1.09, [861] = -0.67, [862] = -0.67, [863] = 0.98, [864] = 2.18, [865] = 2.50, [866] = 2.78, [867] = 2.78, [868] = 3.18, [869] = -1.19, [870] = -1.12, [871] = -0.04, [872] = -3.38, [873] = -3.57, [874] = -4.06, [875] = -4.96, [876] = -6.23, [877] = -5.93, [878] = -5.63, [879] = -5.41, [880] = -4.31, [881] = -3.81, [882] = -2.26, [883] = -1.89, [884] = -1.90, [885] = -2.22, [886] = -2.02, [887] = -2.22, [888] = -1.66, [889] = -1.32, [890] = 2.50, [891] = -1.80, [892] = 1.05, [893] = 1.92, [894] = -2.37, [895] = -2.52, [896] = -2.06, [897] = -2.97, [898] = -3.42, [899] = -3.38, [900] = -3.27, [901] = -3.17, [902] = -2.96, [903] = 0.61, [904] = -2.59, [905] = -2.59, [906] = 1.38, [907] = -1.74, [908] = -5.90, [909] = -6.22, [910] = -6.03, [911] = -1.43, [912] = -2.00, [913] = -2.00, [914] = -2.50, [915] = -3.00, [916] = -3.50, [917] = -4.00, [918] = -4.50, [919] = -4.50, [920] = -4.50, [921] = -4.50, [922] = -4.50, [923] = -4.50, [924] = -4.50, [925] = -4.50, [926] = -4.50, [927] = -4.50, [928] = -4.50, [929] = -4.50, [930] = -4.50, [931] = -4.50, [932] = -4.50, [933] = -4.50, [934] = -4.50, [935] = -4.50, [936] = -4.50, [937] = -4.50 }
local function m_ev_fix(fi)
    if fi < 846.0 then
        local g0 = math.max(802, math.floor(fi)); local g1 = math.min(845, g0 + 1); local gu = fi - g0
        return (M_EV_FIX[g0] or 0.0) * (1.0 - gu) + (M_EV_FIX[g1] or 0.0) * gu + (M_EV_FIX[846] - M_EV_FIX[845])
    end
    local f0 = math.max(802, math.min(937, math.floor(fi)))
    local f1 = math.min(937, f0 + 1)
    local u = math.max(0.0, math.min(1.0, fi - f0))
    return (M_EV_FIX[f0] or 0.0) * (1.0 - u) + (M_EV_FIX[f1] or 0.0) * u
end
M_K.KT = { [794] = 794, [795] = 795, [796] = 796, [797] = 797, [798] = 797.5, [799] = 798, [800] = 799, [801] = 800, [802] = 801, [803] = 802, [804] = 804, [805] = 804.5, [806] = 805, [807] = 806, [808] = 807, [809] = 809, [810] = 809.5, [811] = 810, [812] = 812, [813] = 812.5, [814] = 813, [815] = 815, [816] = 815.5, [817] = 816, [818] = 818, [819] = 819, [820] = 820, [821] = 820.5, [822] = 821, [823] = 822, [824] = 824, [825] = 824.5, [826] = 825, [827] = 826, [828] = 827, [829] = 828, [830] = 829, [831] = 830.5, [832] = 832, [833] = 833, [834] = 834, [835] = 835, [836] = 836, [837] = 836.5, [838] = 837, [839] = 839, [840] = 839.5, [841] = 840, [842] = 842, [843] = 842.5, [844] = 843, [845] = 844, [846] = 846, [847] = 847, [848] = 848, [849] = 848.5, [850] = 849, [851] = 850, [852] = 851, [853] = 852, [854] = 853, [855] = 854, [856] = 855, [857] = 857, [858] = 858, [859] = 859, [860] = 860, [861] = 860.5, [862] = 861, [863] = 862, [864] = 864, [865] = 865, [866] = 866, [867] = 866.5, [868] = 867, [869] = 868, [870] = 869, [871] = 870, [872] = 872, [873] = 873, [874] = 874, [875] = 875, [876] = 876, [877] = 877, [878] = 878, [879] = 879, [880] = 880, [881] = 881, [882] = 882, [883] = 883, [884] = 884, [885] = 885, [886] = 886, [887] = 887, [888] = 888, [889] = 889, [890] = 890, [891] = 891, [892] = 892, [893] = 893, [894] = 894, [895] = 895, [896] = 896, [897] = 897, [898] = 898, [899] = 899, [900] = 900, [901] = 902, [902] = 903, [903] = 904, [904] = 905, [905] = 905.5, [906] = 906, [907] = 907, [908] = 909, [909] = 910, [910] = 911, [911] = 912, [912] = 912.5, [913] = 913, [914] = 914, [915] = 915, [916] = 917, [917] = 918, [918] = 918.5, [919] = 919, [920] = 920, [921] = 921, [922] = 922, [923] = 923, [924] = 924, [925] = 926, [926] = 926.5, [927] = 927, [928] = 928, [929] = 930, [930] = 931, [931] = 932, [932] = 932.5, [933] = 933, [934] = 935, [935] = 935.5, [936] = 936, [937] = 938, [938] = 938.5, [939] = 939 }
M_K.k_of_t = function(t)
    if t <= 794.0 or t >= 939.0 then return t end
    local a = math.floor(t); local u = t - a
    local k0 = M_K.KT[a] or a; local k1 = M_K.KT[a + 1] or (k0 + 1.0)
    return k0 + (k1 - k0) * u
end
M_K.DOOR_OPEN = { {777,53.5}, {797.5,53.5}, {801.5,62.5}, {802,62.5}, {810,58.5}, {824,57.25}, {835,56.9}, {845,60.5}, {850,63.2}, {857,67.5}, {861,67.0}, {868,66.0}, {878,65.0}, {888,51.85}, {896,51.85}, {904,56.0}, {912,54.0} }
M_K.DOOR_T = { {911.0, 54.0}, {913.0, 56.5}, {918.0, 54.5}, {921.0, 53.5}, {925.0, 54.0}, {926.0, 52.1}, {927.0, 49.6}, {928.0, 47.1}, {929.0, 44.3}, {930.0, 43.4}, {931.0, 43.0}, {932.0, 42.6}, {933.0, 41.0}, {934.0, 39.0}, {935.0, 35.6}, {936.0, 17.5}, {937.0, 0.0}, {939.0, 0.0} }
M_K.END_DX = { {911.0, 0.0}, {913.0, 0.0}, {913.5, 0.0}, {917.5, 0.0}, {918.0, 0.0}, {921.0, 0.0}, {925.0, 0.0}, {929.0, 0.0}, {932.0, 0.0}, {935.0, 0.0}, {937.0, 0.0} }
M_K.END_DY = { {911.0, 0.0}, {913.0, 0.0}, {913.5, 0.0}, {917.5, -0.007}, {918.0, -0.007}, {921.0, -0.010}, {925.0, 0.019}, {929.0, 0.0}, {930.0, -0.015}, {932.0, 0.0}, {935.0, 0.0}, {937.0, 0.0} }
M_K.END_DZ = { {911.0, 0.0}, {913.0, 0.0}, {913.5, 0.0}, {917.5, 0.025}, {918.0, 0.025}, {921.0, 0.019}, {925.0, 0.044}, {929.0, 0.0}, {930.0, -0.012}, {932.0, 0.023}, {935.0, 0.0}, {937.0, 0.0} }
M_K.END_FIG = { [912] = 2.29, [913] = 2.29, [914] = 2.29, [915] = 2.29, [916] = -4.14, [917] = -4.14, [918] = -4.14, [919] = -5.39, [920] = -4.91, [921] = -5.20, [922] = -5.62, [923] = -5.44, [924] = -5.31, [925] = -4.88, [926] = -4.50, [927] = -4.40, [928] = -4.63, [929] = -4.98, [930] = -4.75, [931] = -9.1, [932] = -4.60, [933] = -9.1, [934] = -9.1, [935] = -4.3, [907] = 0.7, [908] = 0.9, [909] = 1.1, [910] = 1.3, [911] = 1.6 }
M_K.END_LW = 0.8175
M_K.TURN_AX = -0.1596
M_K.TURN_AY = 0.5478
M_K.TURN_AZ = -0.8212
M_K.TURN_DEG = { {932.0, 0.0}, {935.0, 15.0}, {937.0, 15.0} }
M_K.turn_mat = function(te, cx, cy, cz)
    local a = math.rad(sample_curve(M_K.TURN_DEG, te))
    local c, s, x, y, z = math.cos(a), math.sin(a), M_K.TURN_AX, M_K.TURN_AY, M_K.TURN_AZ
    local k = 1.0 - c
    local r = { c + x * x * k, x * y * k - z * s, x * z * k + y * s, 0,   y * x * k + z * s, c + y * y * k, y * z * k - x * s, 0,   z * x * k - y * s, z * y * k + x * s, c + z * z * k, 0,   0, 0, 0, 1 }
    return mat4_mul(mat4_tr(cx, cy, cz), mat4_mul(r, mat4_tr(-cx, -cy, -cz)))
end
M_K.END_SKR = { {915.0, 1.0}, {916.0, 1.12}, {928.0, 1.12}, {929.0, 1.25}, {930.0, 1.14}, {939.0, 1.14} }
M_K.END_SKB = { {915.0, 1.0}, {916.0, 1.04}, {924.0, 1.04}, {925.0, 0.92}, {928.0, 1.0}, {929.0, 0.92}, {939.0, 0.90} }
M_K.END_SOFT = {
    {901,1.0}, {903,1.76}, {905,1.57}, {906,1.78}, {907,1.81}, {909,1.43}, {911,1.52}, {913,1.85}, {914,1.29},
    {917,1.25}, {918,2.24}, {920,1.88}, {924,1.89}, {927,2.23}, {930,2.1}, {932,2.04}, {935,2.8}, {935.5,1.64}, {937,1.3}, {939,1.3},
}
M_K.TREMBLE = { {802.0, 0.8}, {915.0, 0.8}, {919.0, 1.6}, {930.0, 1.6}, {935.0, 2.2}, {937.0, 2.2} }
M_K.END_JY = { {918.0, 0.0}, {919.0, 0.008}, {920.0, 0.012}, {921.0, 0.0}, {922.0, 0.016}, {923.0, 0.025}, {924.0, 0.022}, {925.0, 0.0}, {926.0, 0.009}, {927.0, 0.0}, {928.0, -0.003}, {929.0, 0.0} }
M_K.END_JZ = { {918.0, 0.0}, {919.0, 0.0}, {920.0, 0.003}, {921.0, 0.0}, {922.0, 0.006}, {923.0, 0.007}, {924.0, 0.009}, {925.0, 0.0}, {926.0, -0.003}, {927.0, -0.007}, {928.0, -0.010}, {929.0, 0.0} }
M_K.end_d = function(c, te)
    if te >= 917.5 and te <= 929.0 then
        if c == M_K.END_DY then return sample_curve(M_K.END_JY, te) elseif c == M_K.END_DZ then return sample_curve(M_K.END_JZ, te) end
        return 0.0
    end
    return sample_curve(c, te)
end
M_K.END_CUFF = { {910.0, 0.7}, {911.0, 1.0}, {915.0, 1.0}, {917.0, 1.3}, {924.0, 1.5}, {940.0, 1.5} }
M_K.END_FAR = { {880.0, 1.0}, {887.0, 0.43}, {892.0, 0.15}, {896.0, 0.60}, {906.0, 0.75}, {910.0, 0.75}, {915.0, 0.70}, {917.0, 0.70}, {940.0, 0.70} }
M_K.END_HAND = {
    {802,0.78}, {845,0.78}, {851,0.66}, {862,0.66}, {870,1.0}, {882,1.0}, {888,1.46}, {892,1.05},
    {897,2.25}, {901,2.125}, {903,2.13}, {905,2.51}, {906,1.98}, {907,1.84}, {909,1.12}, {910,1.0},
    {915,1.0}, {917,2.1}, {921,3.3}, {925,3.6}, {929,2.8}, {932,1.6}, {935,0.75},
}
M_K.flash_floor = 5.0
M_K.PAN_JAMB = {
    {896, 1.0}, {897, 1.30}, {898, 2.94}, {899, 4.3}, {900, 4.4}, {901, 2.2}, {902, 1.0},
    {903, 0.55}, {904, 0.58}, {905, 0.64}, {906, 1.55}, {907, 1.25}, {908, 1.40}, {909, 1.22}, {910, 1.04}, {911, 1.0}
}
M_K.PAN_LEAF = {
    {895, 1.0}, {896, 1.9}, {898, 2.1}, {899, 3.6}, {900, 2.0}, {902, 1.75},
    {903, 1.65}, {904, 1.30}, {905, 1.27}, {906, 2.8}, {907, 2.1}, {908, 0.17}, {910, 0.13}, {911, 1.0}
}
M_K.END_LCON = { [919] = 0.8, [920] = 0.8, [921] = 0.65, [922] = 0.6, [923] = 0.62, [924] = 0.67, [925] = 0.85, [931] = 0.10, [933] = 0.10, [934] = 0.10 }
M_K.slam_lm0 = 1.8
M_K.slam_lm = 2.25
M_K.END_JAMB = { [930] = 1.28, [933] = 0.27, [934] = 0.64, [936] = 0.50, [937] = 0.28 }
M_K.END_LEAF = { [911] = 1.45, [913] = 1.60, [918] = 1.10, [919] = 0.62, [921] = 0.90, [922] = 0.71, [923] = 0.77, [924] = 0.83, [926] = 1.20, [927] = 1.35, [928] = 1.12, [929] = 0.80, [931] = 0.85, [932] = 0.74, [933] = 0.74, [934] = 0.68, [936] = 0.90 }
M_K.CARRY_X = { {902,0.000}, {904,0.001}, {905,0.003}, {906,0.008}, {907,0.015}, {908,0.014}, {910,0.009}, {911,0.009}, {913,0.014}, {913.5,0.014}, {917.5,0.000} }
M_K.CARRY_Y = { {902,0.000}, {903,0.000}, {904,-0.006}, {905,-0.007}, {906,-0.012}, {907,-0.017}, {908,-0.008}, {910,0.001}, {911,0.003}, {913,0.016}, {913.5,0.016}, {917.5,0.000} }
M_K.CARRY_Z = { {902,0.000}, {903,-0.003}, {904,0.006}, {905,0.017}, {906,0.029}, {907,0.032}, {908,0.037}, {910,0.045}, {911,0.049}, {913,0.060}, {913.5,0.060}, {917.5,0.000} }
M_K.END_EYE = { {917.5,0.32}, {919,0.38}, {921,0.41}, {925,0.37}, {928,0.43}, {931,0.39}, {933,0.27}, {935,0.32} }
M_K.END_GLOSS = { {901,1.0}, {903,0.38}, {906,0.53}, {909,0.64}, {911,0.34}, {913,0.26}, {916,1.0} }
M_K.END_HAIR = { {901,1.0}, {903,1.42}, {907,1.31}, {910,1.0}, {914,1.0}, {918,2.42}, {924,2.40}, {928,2.25}, {930,1.89}, {931,1.0}, {934,1.0}, {935,1.82} }
M_K.END_SKIN = { {901,1.0}, {903,0.93}, {905,1.0}, {907,0.94}, {910,0.93}, {911,0.97}, {913,0.88}, {918,1.0}, {921,1.08}, {926,1.10}, {930,1.068}, {931,1.0}, {932,0.88}, {934,1.0}, {935,0.99} }
M_K.HAIR_K = { {802.0, 0.13}, {880.0, 0.18}, {888.0, 0.14}, {892.0, 0.27}, {904.0, 0.21}, {912.0, 0.13}, {918.0, 0.34}, {918.5, 0.62}, {919.0, 0.56}, {920.0, 0.46}, {926.0, 0.34}, {931.0, 0.45}, {932.0, 0.125}, {932.5, 0.02}, {933.0, 0.02}, {934.0, 0.17}, {935.0, 0.16}, {935.5, 0.028}, {936.0, 0.09}, {939.0, 0.07} }
M_K.END_HOFF = { 0.372, -0.367, 0.265 }
M_K.look_1d = function(fi)
    disable_all_lights()
    StageScene.SetPropTint("door2", 0.21, 0.29, 0.31, 1.0)
    StageScene.SetPropTint("pt_door2_frame", 0.10, 0.15, 0.20, 1.0)
    StageScene.SetPropVisible("open_set_haze", false)
    StageScene.SetPropVisible("open_set_glow", false)
    StageScene.SetLightPos("Light_Window1_DaylightKey", -0.84, 2.02, 2.02)
    StageScene.SetLightAim("Light_Window1_DaylightKey", 0.88, -0.18, 0.45, 118.0, 72.0, 7.5)
    StageScene.SetLight("Light_Window1_DaylightKey", true, 720.0, 0.64, 0.82, 1.00)
    StageScene.SetLightPos("Light_Corridor_MidFill", -0.45, 1.68, 4.95)
    StageScene.SetLightAim("Light_Corridor_MidFill", 0.72, -0.52, 0.46, 152.0, 102.0, 6.8)
    StageScene.SetLight("Light_Corridor_MidFill", true, 660.0, 0.68, 0.84, 1.00)
    StageScene.SetLightPos("L_door2_p1c_fill", -0.58, 1.38, 5.15)
    StageScene.SetLightAim("L_door2_p1c_fill", 0.84, -0.30, 0.45, 148.0, 96.0, 6.5)
    StageScene.SetLight("L_door2_p1c_fill", true, 700.0, 0.72, 0.86, 1.00)
    StageScene.SetLightPos("L_window_bounce", -0.85, 1.95, 2.10)
    StageScene.SetLight("L_window_bounce", true, 1250.0, 0.70, 0.86, 1.00)
    StageScene.SetLightPos("L_right_near_fill", 0.00, 1.55, -0.45)
    StageScene.SetLight("L_right_near_fill", true, 380.0, 0.68, 0.82, 0.96)
    apply_fog(FOG_1E)
    apply_look(LOOK_1E, false)
    StageScene.SetFilmicGrade(0.90, 0.94, 0.34, 0.94, 0.94, 0.97, 1.01, 1.02, 1.00, 0.96, 0.024, 0.028, 0.036)
    StageScene.SetDofFocusTarget(false, 0.0, 0.0, 0.0)
    StageScene.SetDof(true, 1.95, 2.2, 38.0, false, 0.0)
    StageScene.SetBloom(0.90, 1.15, 1.65)
    local dip_1000 = math.exp(-((fi - 1000.0) / 14.0) ^ 2)
    local dim = 0.75 * smoothstep((fi - 979.0) / 55.0)
    StageScene.SetGrade(0.88, 0.96, 1.06, -0.88 - 0.56 * dip_1000 - dim, 0.56, 0.90,
                        0.012, 0.015, 0.020, 0.80, true)
    StageScene.SetLight("L_1c_gloss", false, 0.0, 1.0, 1.0, 1.0)
    reset_door_reflections()
end
local function apply_phase1c_frame(fi_float)
    local m = ConceptLoop.markers
    fi_float = clamp(fi_float, 740.0, 939.0)
    M_K.ft = fi_float
    fi_float = M_K.k_of_t(fi_float)
    local fi = clamp(math.floor(fi_float + 0.5), 740, 939)
    local trk = load_p1c_track()
    local row = trk and trk[clamp(fi, 777, 939)]
    local open_deg, room_lm, front_lm, day_lm = 42.0, 0.0, 0.0, 2600.0
    local ev_pin, gr, gg, gb, warm_t = -6.30, 0.99, 1.02, 1.06, 0.0
    if row then
        open_deg, room_lm, front_lm, day_lm = row[1], row[2], row[3], row[4]
        ev_pin, gr, gg, gb, warm_t = row[5], row[6], row[7], row[8], row[9]
    end
    if ConceptLoop.child_head_enabled then
        open_deg = sample_shot1c_door_angle(clamp(fi_float, 777.0, 939.0), open_deg)
        if fi_float <= 916.0 then
            local staged_open = sample_curve(M_K.DOOR_OPEN, fi_float)
            if fi_float > 912.0 then
                staged_open = lerp(staged_open, math.max(open_deg, 54.0), (fi_float - 912.0) / 4.0)
            end
            open_deg = staged_open + M_K.door1 * smoothstep((fi_float - 840.0) / 10.0) * (1.0 - smoothstep((fi_float - 879.0) / 6.0))
                                   + M_K.door2 * smoothstep((fi_float - 879.0) / 6.0) * (1.0 - smoothstep((fi_float - 898.0) / 6.0))
        elseif fi_float < 934.0 then
            open_deg = sample_curve({
                {916.0, math.max(open_deg, 54.0)}, {925.0, 48.0}, {931.0, 12.0}, {934.0, 0.0},
            }, fi_float)
        end
        if M_K.ft > 911.0 then open_deg = sample_curve(M_K.DOOR_T, M_K.ft) end
    end
    local w892 = smoothstep((fi_float - 879.0) / 6.0) * (1.0 - smoothstep((fi_float - 896.0) / 5.0))
    ConceptLoop.door2_open_deg = open_deg
    StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -open_deg, 0.0, 1.0, 1.0, 1.0)
    local jamb_gain = sample_curve({
        {777.0, 0.56}, {803.0, 0.27}, {861.0, 0.33}, {885.0, 0.68},
        {892.0, 0.54}, {896.0, 1.05}, {900.0, 0.80}, {925.0, 0.48},
    }, fi_float)
    local door_r = sample_curve({
        {777.0, 1.00}, {803.0, 1.12}, {861.0, 1.00}, {885.0, 1.24},
        {892.0, 1.30}, {896.0, 0.82}, {900.0, 1.00}, {925.0, 1.00},
    }, fi_float)
    local door_g = sample_curve({
        {777.0, 0.99}, {803.0, 1.12}, {861.0, 0.99}, {885.0, 1.18},
        {892.0, 1.29}, {896.0, 0.78}, {900.0, 0.99}, {925.0, 0.99},
    }, fi_float)
    local door_b = sample_curve({
        {777.0, 0.94}, {803.0, 1.03}, {861.0, 0.90}, {885.0, 1.02},
        {892.0, 1.24}, {896.0, 0.72}, {900.0, 0.94}, {925.0, 0.94},
    }, fi_float)
    local jamb_k = sample_curve({
        {803.0, 0.46}, {812.0, 0.56}, {823.0, 0.19}, {840.0, 0.23}, {846.0, 0.40}, {856.0, 0.52}, {861.0, 0.55}, {870.0, 0.80}, {878.0, 1.02}, {884.0, 0.40}, {888.0, 0.85},
        {892.0, 1.60}, {896.0, 1.30}, {900.0, 0.55}, {901.0, 0.42}, {904.0, 0.52}, {908.0, 0.45}, {912.0, 0.32}, {913.0, 0.40}, {914.0, 0.14}, {918.5, 1.22}, {919.0, 1.06}, {920.0, 1.26}, {921.0, 1.43}, {922.0, 1.26}, {923.0, 1.24}, {924.0, 1.26}, {926.0, 1.34}, {926.5, 1.13}, {927.0, 0.82}, {928.0, 0.61}, {930.0, 0.45}, {931.0, 0.43}, {932.0, 0.32}, {932.5, 0.41}, {933.0, 1.45}, {935.0, 0.73}, {935.5, 0.23}, {936.0, 0.58}, {938.0, 0.83}, {940.0, 0.60},
    }, fi_float)
    local door_k = sample_curve({
        {810.0, 3.00}, {818.0, 3.00}, {826.0, 1.80}, {834.0, 1.60}, {840.0, 1.33}, {844.0, 0.96}, {848.0, 0.95}, {856.0, 0.98}, {861.0, 1.45}, {870.0, 1.45}, {878.0, 2.60}, {884.0, 1.27}, {888.0, 0.92},
        {892.0, 0.72}, {896.0, 0.90}, {900.0, 1.00}, {904.0, 0.43}, {908.0, 0.55}, {912.0, 0.95}, {916.0, 1.00},
    }, fi_float)
    if fi_float < 801.5 then jamb_k = 1.0; door_k = 1.0 end
    if M_K.ft and M_K.ft > 895 and M_K.ft <= 910.5 then
        jamb_k = jamb_k * sample_curve(M_K.PAN_JAMB, M_K.ft)
        door_k = door_k * sample_curve(M_K.PAN_LEAF, M_K.ft)
    end
    if M_K.ft and M_K.ft > 910.5 then jamb_k = jamb_k * (M_K.END_JAMB[math.floor(M_K.ft + 0.5)] or 1.0) end
    if M_K.ft and M_K.ft > 910.5 then door_k = door_k * (M_K.END_LEAF[math.floor(M_K.ft + 0.5)] or 1.0) * (M_K.END_LCON[math.floor(M_K.ft + 0.5)] or 1.0) end
    door_k = door_k * sample_curve({
        {777,1.66},{790,1.48},{798,2.62},{803,1.55},{804,0.90},{814,0.92},
        {816,1.65},{822,1.74},{823,0.70},{830,0.75},{845,0.54},{851,0.77},{856,1.0},
    }, M_K.ft)
    door_k = door_k * (M_K.hs(3) or 1.0) * M_K.he(3)
    M_K.leaf_up = 1.0
    if M_K.ft and M_K.ft > 863.5 and M_K.ft < 890.5 then
        door_k = door_k * M_K.fit("leaf")
        door_r, door_b = door_r * M_K.fit("lr"), door_b * M_K.fit("lb")
        local cap = (M_K.ft > 868.5) and lerp(0.30, 1.12, smoothstep((M_K.ft - 874.0) / 5.0)) or 1.12
        M_K.leaf_up = math.max(1.0, door_k * math.max(door_r, door_g, door_b) / cap)
        door_k = door_k / M_K.leaf_up
    else
        door_k = door_k * M_K.fit("leaf")
    end
    jamb_k = jamb_k * (M_K.hs(4) or 1.0) * M_K.he(1) * M_K.fit("jamb") / M_K.leaf_up
    if M_K.ft and M_K.ft > 896.0 and M_K.ft < 935.0 then door_r, door_b = door_r * 0.95, door_b * 1.10 end
    StageScene.SetPropTint("door2", door_r * door_k, door_g * door_k, door_b * door_k, 1.0)
    local m_jw = math.sqrt(sample_curve({ {800.0, 1.18}, {803.0, 1.42}, {824.0, 1.50}, {859.0, 1.32}, {885.0, 1.32}, {892.0, 1.75}, {898.0, 1.25}, {908.0, 1.18}, {912.0, 2.1}, {913.0, 1.9}, {918.5, 1.9}, {920.0, 2.5}, {922.0, 2.1}, {926.0, 3.0}, {928.0, 2.9}, {931.0, 3.1}, {932.5, 3.6}, {935.0, 2.2}, {936.0, 1.8}, {938.0, 1.45}, {940.0, 1.45} }, fi_float) / 1.18)
    m_jw = m_jw * (M_K.hs(9) or 1.0) * M_K.he(2)
    local m_red = smoothstep((M_K.ft - 884.0) / 3.0) * (1.0 - smoothstep((M_K.ft - 889.5) / 1.5))
    StageScene.SetPropTint("pt_door2_frame", jamb_gain * jamb_k * 1.04 * m_jw, jamb_gain * jamb_k * 0.98 * (1.0 + 0.11 * m_red) * (M_K.hs(1) and lerp(1.14, 1.22, smoothstep((M_K.ft - 882.0) / 2.0)) or 1.0), jamb_gain * jamb_k * 0.88 * (1.0 - 0.12 * m_red) / m_jw, 1.0)
    local show_ball = (fi_float < 801.5)
    local show_fig = (fi_float >= 801.5 and M_K.ft < 935.5) and not (M_K.ft > 913.5 and M_K.ft < 917.5)
    if show_ball then
        StageScene.SetPropVisible("purple_ball", true)
        if fi_float >= 765.0 then
            StageScene.SetPropTint("purple_ball", 2.25, 1.55, 1.06, 1.0)
        else
            StageScene.SetPropTint("purple_ball", 1.0, 1.0, 1.0, 1.0)
        end
        if ConceptLoop.child_head_enabled then
            local bx, by, bz = sample_fig1c_ball_pos(fi_float)
            local roll_deg = ((bx - 1.20) / 0.095) * (180.0 / math.pi)
            StageScene.SetPropTransform("purple_ball", bx, by, bz, 0.0, 0.0, roll_deg, 1.0, 1.0, 1.0)
        else
            StageScene.SetPropTransform("purple_ball", 1.54, 0.095, 6.20, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        end
    else
        StageScene.SetPropVisible("purple_ball", false)
        StageScene.SetPropTint("purple_ball", 1.0, 1.0, 1.0, 1.0)
    end
    StageScene.SetPropVisible("green_ball", false)
    StageScene.SetPropVisible("head_jumpscare", false)
    StageScene.SetPropVisible("mouth_tendril", false)
    local lift_w = smoothstep((fi_float - 880.0) / 7.5) * (1.0 - smoothstep((fi_float - 906.0) / 22.0))
    local fig_shift_x  =  0.00 * lift_w
    local fig_lift_y   =  0.40 * lift_w
    local fig_shift_z  =  0.04 * lift_w
    local lift_roll_x  = -6.00 * lift_w
    local lift_yaw_y   = -16.0 * lift_w
    local lift_pitch_z =  0.00 * lift_w
    local o = ConceptLoop.FIG1C_ORIGIN
    local yaw_use = ConceptLoop.FIG1C_YAW_DEG
    local ox_use, oy_use, oz_use = o[1], o[2], o[3]
    local head_m = (not show_ball) and sample_head_bone_bl(fi_float) or nil
    local group_mat = nil
    local m_end = M_K.ft > 911.0
    if m_end then
        local te = M_K.ft
        fig_shift_x  = M_K.end_d(M_K.END_DX, te)
        fig_lift_y   = 0.40 * M_K.END_LW + M_K.end_d(M_K.END_DY, te)
        fig_shift_z  = 0.04 * M_K.END_LW + M_K.end_d(M_K.END_DZ, te)
    end
    if head_m and (lift_w > 1e-4 or m_end) then
        local hx0, hy0, hz0 = fig1c_bl_to_game_point(head_m[4], head_m[8], head_m[12])
        local m0 = mat4_mul(mat4_tr(o[1], o[2], o[3]), mat4_ry(ConceptLoop.FIG1C_YAW_DEG))
        if m_end then
            local te, lw = M_K.ft, M_K.END_LW
            local h912 = sample_head_bone_bl(912.0)
            hx0, hy0, hz0 = fig1c_bl_to_game_point(h912[4], h912[8], h912[12])
            local r0 = mat4_mul(mat4_rx(-6.00 * lw), mat4_ry(-16.0 * lw))
            local p0 = mat4_mul(mat4_tr(hx0, hy0 + 0.40 * lw, hz0 + 0.04 * lw), mat4_mul(r0, mat4_tr(-hx0, -hy0, -hz0)))
            group_mat = mat4_mul(mat4_tr(M_K.end_d(M_K.END_DX, te), M_K.end_d(M_K.END_DY, te), M_K.end_d(M_K.END_DZ, te)), mat4_mul(p0, m0))
        else
            local r_w = mat4_mul(mat4_rx(lift_roll_x), mat4_mul(mat4_ry(lift_yaw_y), mat4_rz(lift_pitch_z)))
            local m_piv = mat4_mul(mat4_tr(hx0 + fig_shift_x, hy0 + fig_lift_y, hz0 + fig_shift_z),
                                   mat4_mul(r_w, mat4_tr(-hx0, -hy0, -hz0)))
            group_mat = mat4_mul(m_piv, m0)
        end
    end
    local carry_x, carry_y, carry_z = 0.0, 0.0, 0.0
    if group_mat and M_K.ft > 902.0 and M_K.ft < 917.5 then
        carry_x = sample_curve(M_K.CARRY_X, M_K.ft)
        carry_y = sample_curve(M_K.CARRY_Y, M_K.ft)
        carry_z = sample_curve(M_K.CARRY_Z, M_K.ft)
        group_mat = mat4_mul(mat4_tr(carry_x, carry_y, carry_z), group_mat)
    end
    local zoom_1c = sample_curve({
        {740.0, 2.85}, {802.0, 3.10}, {824.0, 3.04}, {845.0, 3.16},
        {858.0, 3.86}, {861.0, 3.90}, {868.0, 3.94}, {878.0, 3.90},
        {888.0, 3.62}, {891.0, 3.62}, {892.0, 3.62}, {896.0, 3.58}, {916.0, 3.15}, {939.0, 2.75},
    }, fi_float)
    ConceptLoop.p1c_zoom_target = zoom_1c
    if ConceptLoop.child_head_enabled then
        StageScene.SetPropVisible("p1c_figure_anim", false)
        if ConceptLoop.child_head_loaded then
            StageScene.SetPropVisible("child_head", false)
        end
        if show_fig and ensure_fig1c_loaded() then
            local f_anim = clamp(fi_float, 802.0, 930.0)
            if group_mat then
                local head_mat = group_mat
                if M_K.ft > 932.0 then
                    local tx, ty, tz = m_headw(fi_float)
                    head_mat = mat4_mul(M_K.turn_mat(M_K.ft, tx, ty, tz), group_mat)
                end
                set_prop_mat4("fig1c_child", head_mat)
                set_prop_mat4("fig1c_child_eyes", head_mat)
                if ConceptLoop.fig1c_hair_ok then set_prop_mat4("fig1c_child_hair", head_mat) end
                set_prop_mat4("fig1c_adult", group_mat)
            else
                StageScene.SetPropTransform("fig1c_child", ox_use, oy_use, oz_use, 0.0, yaw_use, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropTransform("fig1c_child_eyes", ox_use, oy_use, oz_use, 0.0, yaw_use, 0.0, 1.0, 1.0, 1.0)
                if ConceptLoop.fig1c_hair_ok then StageScene.SetPropTransform("fig1c_child_hair", ox_use, oy_use, oz_use, 0.0, yaw_use, 0.0, 1.0, 1.0, 1.0) end
                StageScene.SetPropTransform("fig1c_adult", ox_use, oy_use, oz_use, 0.0, yaw_use, 0.0, 1.0, 1.0, 1.0)
            end
            StageScene.SetPropAnimFrame("fig1c_child", f_anim)
            StageScene.SetPropAnimFrame("fig1c_child_eyes", f_anim)
            if ConceptLoop.fig1c_hair_ok then StageScene.SetPropAnimFrame("fig1c_child_hair", f_anim) end
            StageScene.SetPropAnimFrame("fig1c_adult", f_anim)
            local c_gain = sample_curve({
                {802.0, 1.38}, {803.0, 1.38}, {861.0, 1.135}, {876.0, 1.10}, {882.0, 0.80}, {885.0, 0.70},
                {888.0, 0.72}, {892.0, 0.67}, {896.0, 0.96}, {900.0, 0.70}, {904.0, 0.42}, {912.0, 0.60}, {925.0, 0.96},
            }, fi_float)
            local c_r = sample_curve({
                {802.0, 1.04}, {803.0, 1.04}, {861.0, 1.02}, {876.0, 1.01}, {885.0, 1.00},
                {888.0, 1.00}, {892.0, 1.02}, {896.0, 1.00}, {900.0, 1.00}, {925.0, 1.00},
            }, fi_float)
            local c_g = sample_curve({
                {802.0, 0.99}, {803.0, 0.99}, {861.0, 0.955}, {876.0, 0.99}, {885.0, 1.00},
                {888.0, 1.01}, {892.0, 1.02}, {896.0, 0.99}, {925.0, 0.99},
            }, fi_float)
            local c_b = sample_curve({
                {802.0, 0.93}, {803.0, 0.93}, {861.0, 0.91}, {876.0, 0.92}, {885.0, 0.93},
                {888.0, 0.93}, {892.0, 1.01}, {896.0, 0.94}, {900.0, 0.92}, {925.0, 0.94},
            }, fi_float)
            local a_gain = sample_curve({
                {802.0, 0.56}, {803.0, 0.56}, {861.0, 1.03}, {878.0, 1.15}, {885.0, 0.78},
                {888.0, 0.70}, {892.0, 0.56}, {896.0, 0.30}, {904.0, 0.20}, {910.0, 0.20}, {912.0, 0.085}, {914.4, 0.085}, {917.0, 0.42}, {925.0, 0.44},
            }, fi_float)
            do
                local m_flk = lerp(1.0, M_FLK, smoothstep((fi_float - 882.0) / 3.0) * (1.0 - smoothstep((fi_float - 890.5) / 2.0)))
                c_gain = c_gain * m_flk; a_gain = a_gain * m_flk
            end
            local a_r = sample_curve({{803.0, 1.00}, {861.0, 0.98}, {888.0, 0.95}, {892.0, 0.94}, {896.0, 1.00}}, fi_float)
            local a_g = sample_curve({{803.0, 1.01}, {861.0, 1.00}, {888.0, 1.02}, {892.0, 1.02}, {896.0, 1.01}}, fi_float)
            local a_b = sample_curve({{803.0, 1.00}, {861.0, 0.94}, {888.0, 0.99}, {892.0, 1.02}, {896.0, 1.00}}, fi_float)
            local m_wm = smoothstep((fi_float - 862.0) / 8.0)
            local m_wb = smoothstep((fi_float - 893.0) / 3.0)
            c_r = c_r * lerp(1.0, 1.06, m_wm); c_g = c_g * lerp(1.0, 0.955, m_wm); c_b = c_b * lerp(1.0, 0.97, m_wm) * lerp(1.0, 0.88, m_wb)
            do
                local m_skf = clamp(M_K.ft, 846.0, 912.0)
                local m_skr, m_skb = 2.0 ^ m_tab(M_SKR_FIX, m_skf), 2.0 ^ m_tab(M_SKB_FIX, m_skf)
                c_r = c_r * m_skr; c_b = c_b * m_skb; a_r = a_r * m_skr; a_b = a_b * m_skb
            end
            if m_end then
                local m_er, m_eb = sample_curve(M_K.END_SKR, M_K.ft), sample_curve(M_K.END_SKB, M_K.ft)
                c_r = c_r * m_er; c_b = c_b * m_eb; a_r = a_r * 0.96; a_b = a_b * m_eb
            end
            if m_end and M_K.ft > 915.5 then
                local m_ef = (M_K.END_FIG[math.floor(M_K.ft + 0.5)] or 0.0) + 4.0
                if m_ef < 0.0 then c_gain = c_gain * 2.0 ^ m_ef; a_gain = a_gain * 2.0 ^ m_ef end
                c_gain = c_gain * M_K.end_face
            end
            local skin = c_gain * sample_curve({
                {799,0.8},{802,0.9419},{803,1.0108},{804,1.0601},{805,1.0735},{808,1.1921},
                {809.5,1.2884},{811,1.4207},{813,1.6137},{814,1.6561},{819,1.5523},{822,1.462},
                {823,1.4953},{824,1.4682},{825,1.4905},{826,1.4299},{829,1.4564},{830,1.4427},
                {830.5,1.4012},{831,1.3929},{834,1.2737},{835,1.2034},{839,1.2987},{843,1.451},
                {844,1.3958},{845,1.3287},{849,1.0886},{850,1.0881},{851,1.118},{854,0.8632},
                {857,0.9683},{859,0.8478},{860,1.0732},{860.5,1.0938},{861,1.1506},{862,1.0098},
                {864,1.0439},{866,1.2426},{867,1.349},{868,1.4802},{869,1.7549},{870,0.9079},
                {875,0.8569},{877,0.9436},{878,0.9862},{881,1.104},{882,1.2041},{884,1.13},
                {885,1.0754},{887,1.0424},{888,0.9588},{889,0.8083},{890,0.9845},{891,1.014},
                {891.5,0.9529},{892,0.8829},{893,0.7527},{894,0.9032},{895,0.8939},{896,0.859},
                {898,0.7164},{899,0.664},{900,0.6156},{902,0.6115},{904,0.7297},{906,0.86},
                {910,1},
            }, fi_float)
            local warm = 1.0 - smoothstep((fi_float - 866.0) / 12.0)
            c_r = c_r * (1.0 - 0.082 * warm) * sample_curve({
                {802,1.089},{814,1.081},{824,1.156},{835,1.122},{843,1.136},{857,1.281},{858,1.261},
                {860,1.186},{861,1.141},{869,1.592},{870,1.378},{871,1.211},{876,1.067},{878,1.1},
                {884,1.059},{888,1.162},{893,1.101},{897,1.013},{900,0.975},{906,1.0},
            }, fi_float)
            c_g = c_g * (1.0 + 0.028 * warm - 0.094 * math.exp(-((fi_float - 869.0) / 1.9) ^ 2))
            c_b = c_b * (0.937 + 0.032 * warm - 0.157 * math.exp(-((fi_float - 861.0) / 4.0) ^ 2))
            local floor_flash = 1.0 - smoothstep((fi_float - 834.0) / 12.0)
            c_r = c_r * (1.0 + 0.045 * floor_flash)
            c_b = c_b * (1.0 + 0.18 * floor_flash)
            a_g = a_g * (1.0 + 0.12 * warm)
            a_b = a_b * (1.0 - 0.05 * warm)
            if M_K.ft > 901.0 then skin = skin * sample_curve(M_K.END_SKIN, M_K.ft) end
            skin = skin * M_K.fit("skin")
            c_r, c_b, a_r, a_b = c_r * M_K.fit("skr"), c_b * M_K.fit("skb"), a_r * M_K.fit("ar"), a_b * M_K.fit("ab")
            StageScene.SetPropTint("fig1c_child", skin * c_r, skin * c_g, skin * c_b, 1.0)
            StageScene.SetPropMaterialScale("fig1c_child", "Child_RemyTeeth", sample_curve({
                {802,0.24},{844,0.12},{861,0.21},{871,0.18},{891,0.42},{913,1.0},
            }, fi_float))
            StageScene.SetPropTint("fig1c_adult", a_gain * a_r, a_gain * a_g, a_gain * a_b, 1.0)
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_NativeGreyShirt", (M_K.ft > 868.5 and M_K.ft < 890.5) and 0.05 or 1.0)
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_NativeGreyShirt_", M_K.fit("near") * ((M_K.ft > 910.5) and sample_curve(M_K.END_CUFF, M_K.ft) or sample_curve({{884,1.0},{889,1.1},{893,1.4},{896,1.4},{903,1.15},{910,1.0}}, fi_float)))
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_FarGreyShirt_", M_K.fit("far") * sample_curve(M_K.END_FAR, M_K.ft))
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_NativeFootSkin",
                sample_curve({{803,0.38},{830,0.31},{845,0.23},{854,0.45},{861,1.0}}, fi_float)
                * lerp(1.0, 0.09, smoothstep((M_K.ft - 883.0) / 7.0)))
            local near_hand = sample_curve({
                {802,1.0794},{804,1.2489},{809.5,0.7374},{811,0.6871},{813,0.693},{814,0.713},
                {819,0.7788},{822,0.7668},{824,0.7973},{825,0.6753},{830.5,0.4266},{835,0.341},
                {839,0.6101},{842,1.1187},{844,1.172},{848,1.0937},{850,1.323},{851,1.3761},
                {854,1.1312},{855,1.1443},{857,1.3418},{858,1.374},{860,1.7345},{860.5,1.6298},
                {862,1.6051},{866,1.6463},{868,1.6298},{869,1.7012},{870,1.4182},{871,1.2775},
                {874,1.2471},{879,1.412},{882,1.2408},{884,0.9125},{885,0.834},{887,0.831},
                {888,0.7744},{889,0.8469},{890,0.8125},{892,1.2182},{893,0.9627},{894,1.1378},
                {898,0.6856},{900,0.6984},{905,0.8253},{906,0.8672},{910,1},
            }, fi_float)
            local far_hand = sample_curve({
                {802,1.823},{814,1.577},{824,1.875},{838,1.849},{846,1.146},{850,1.03},{856,1.334},
                {862,1.751},{871,1.589},{879,1.789},{884,1.351},{888,0.866},{892,0.768},{898,0.635},
                {900,0.619},{906,0.56},{915,0.56},{916,0.5},
            }, fi_float)
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_FarHandSkin", far_hand * M_K.fit("hand_far"))
            StageScene.SetPropMaterialScale("fig1c_adult", "Adult_NativeHandSkin", near_hand * M_K.fit("hand_near") * sample_curve(M_K.END_HAND, M_K.ft))
            StageScene.SetPropVisible("fig1c_child", true)
            if ConceptLoop.fig1c_hair_ok then
                local hk = c_gain * sample_curve(M_K.HAIR_K, fi_float)
                hk = hk * sample_curve({
                    {802,5.3172},{805,4.0751},{809.5,3.0348},{813,2.7078},{814,2.5475},{819,2.142},
                    {822,2.6844},{824,2.257},{825,1.8687},{829,2.0485},{830.5,1.9262},{835,1.94},
                    {839,2.6071},{842,2.9157},{848,3.0692},{849,3.1541},{850,2.9713},{857,1.8016},
                    {859,2.5429},{860,3.1853},{861,4.6617},{862,4.2505},{865,4.4343},{867,4.1435},
                    {868,5.436},{869,5.7075},{870,4.5807},{871,4.4754},{876,2.9838},{877,3.0176},
                    {878,3.4205},{881,3.538},{884,4.2561},{886,5.1567},{888,5.2739},{889,4.2557},
                    {890,2.7019},{891,2.9059},{892,3.2158},{893,2.704},{894,2.1286},{896,1.9335},
                    {898,3.5892},{899,4.4664},{900,4.8977},{902,4.3007},{904,3.3549},{906,2.3373},
                    {910,1},
                }, fi_float)
                if M_K.ft > 901.0 then hk = hk * sample_curve(M_K.END_HAIR, M_K.ft) end
                hk = hk * M_K.fit("hair")
                StageScene.SetPropTint("fig1c_child_hair", hk, hk, hk * 1.04, 1.0)
                StageScene.SetPropVisible("fig1c_child_hair", true)
            end
            do
                local ek = sample_curve({
                    {802,5.2844},{804,5.1442},{805,4.6928},{812,4.737},{813,4.889},{822,5.6014},
                    {824,5.9913},{829,4.5198},{835,4.061},{837,3.7133},{839,6.368},{841,3.7797},
                    {842,3.2755},{843,3.2779},{844,2.8711},{848,4.6733},{849,4.8575},{850,4.6958},
                    {854,3.1421},{856,2.2659},{857,1.9296},{858,2.8268},{859,3.0664},{860,3.7677},
                    {861,3.6428},{862,4.6562},{862.25,4.5775},{862.5,4.4157},{863,3.8968},{863.5,3.2047},
                    {864,2.4394},{864.125,2.9585},{864.25,3.3614},{864.375,3.6538},{864.5,3.8426},{864.625,3.9361},
                    {864.75,3.9447},{864.875,3.8807},{865,3.7571},{865.5,3.0601},{865.625,2.9098},{865.75,2.8137},
                    {865.875,2.7979},{866,2.89},{867,4.1491},{868,6.383},{869,9.0252},{871,6.2402},
                    {876,4.992},{877,4.552},{878,3.7099},{879,2.83},{880,2.6216},{881,2.357},
                    {882,1.7569},{884,0.8966},{885,0.6347},{886.5,0.34},{887,0.3213},{887.375,0.405},
                    {887.844,0.3932},{888,0.4205},{888.25,0.7181},{889,2.0589},{890,0.4391},{891,0.6423},
                    {892,0.7769},{892.125,0.7869},{892.375,0.8864},{892.656,1.0942},{893,1.3745},{893.5,2.1063},
                    {893.75,2.4008},{894,2.5848},{895,2.6232},{896,2.9661},{898,2.2743},{899,1.8826},
                    {900,1.6481},{904,1.3344},{910,1},
                }, fi_float)
                local eye_fade = lerp(1.0, 0.55, smoothstep((fi_float - 893.5) / 2.5))
                ek = ek * ((m_end and M_K.ft > 915.5) and sample_curve(M_K.END_EYE, M_K.ft) or eye_fade)
                StageScene.SetPropTint("fig1c_child_eyes", c_gain * ek * c_r, c_gain * ek * c_g, c_gain * ek * c_b, 1.0)
                StageScene.SetPropVisible("fig1c_child_eyes", true)
            end
            StageScene.SetPropVisible("fig1c_adult", true)
            update_fig1c_centipedes(f_anim, ox_use, oy_use, oz_use, yaw_use, group_mat)
        else
            hide_fig1c_props()
        end
    else
        hide_fig1c_props()
        StageScene.SetPropVisible("p1c_figure_anim", show_fig)
        if show_fig then
            StageScene.SetPropTransform("p1c_figure_anim", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetPropAnimFrame("p1c_figure_anim", fi_float)
        end
    end
    local dr = lerp(0.84, 1.00, warm_t)
    local dg = lerp(0.88, 0.96, warm_t)
    local db = lerp(0.90, 0.84, warm_t)
    if ConceptLoop.child_head_enabled and M_K.ft >= 937.5 then
        StageScene.SetPropVisible("open_set_door2_haze", false)
        M_K.look_1d(939.0)
    elseif ConceptLoop.child_head_enabled then
        StageScene.SetPropVisible("open_set_door2_haze", false)
        local fog_l = sample_curve({
            {777.0, 0.20}, {780.0, 0.16}, {792.0, 0.04}, {796.0, 0.00}, {801.5, 0.00},
            {802.0, 0.08}, {824.0, 0.08}, {845.0, 0.22}, {861.0, 1.00},
            {878.0, 0.75}, {892.0, 0.16}, {912.0, 0.06}, {930.0, 0.06},
        }, fi_float)
        local f_dens = 0.014 + 0.012 * fog_l
        local f_r = 0.05 + 0.14 * fog_l
        local f_g = 0.14 + 0.22 * fog_l
        local f_b = 0.28 + 0.34 * fog_l
        StageScene.SetAtmosphere(f_dens, f_r, f_g, f_b, 0.8, 6.8, 0.018, 0.036, 0.062)
        local hx, hy, hz = o[1], 0.16, o[3]
        if show_ball then
            hx, hy, hz = sample_fig1c_ball_pos(fi_float)
        elseif head_m then
            hx, hy, hz = fig1c_bl_to_game_point(head_m[4], head_m[8], head_m[12])
            hx = hx + fig_shift_x
            hy = hy + fig_lift_y
            hz = hz + fig_shift_z
            if m_end then
                local ax, ay, az = m_headw(fi_float)
                hx, hy, hz = ax + M_K.END_HOFF[1], ay + M_K.END_HOFF[2], az + M_K.END_HOFF[3]
            end
            hx, hy, hz = hx + carry_x, hy + carry_y, hz + carry_z
        end
        if show_fig and fi_float < 858.0 then
            local x, y, z = m_headw(fi_float)
            local w = smoothstep((fi_float - 846.0) / 12.0)
            hx, hy, hz = lerp(x, hx, w), lerp(y, hy, w), lerp(z, hz, w)
        end
        local cull_lights = {
            "Light_Window1_DaylightKey", "Light_Window1_SkyBounce", "Light_Window1_FloorBounce",
            "Light_Corridor_MidFill", "Light_Corridor_FarGloom", "Light_Door2_InteriorWarm",
            "L_window_sky", "L_window_reveal", "L_sill_bounce", "L_window_sun", "L_left_wall_sun",
            "L_window_bounce", "L_right_near_fill", "L_floor_sheen", "L_right_wall_fill",
            "L_door2_daylight", "L_seg1_bulb", "L_door2_slant", "L_door2_reveal",
            "L_toy_robot", "L_toy_cyan", "L_toy_orange", "L_kneeling_rim",
            "L_1g_flash", "L_1g_slug_olive", "L_1g_toy_purple", "L_1g_toy_green", "L_ambush_flash",
            "L_seg3_bulb1", "L_seg3_bulb2", "L_exhaust_fans", "L_exhaust_fan_L", "L_exhaust_fan_R",
            "L_stairs_bulb", "L_stairs_mid",
        }
        for _, ln in ipairs(cull_lights) do
            StageScene.SetLight(ln, false, 0.0, 1.0, 1.0, 1.0)
        end
        disable_toy_set_lights()
        local key_gain = sample_curve({
            {777.0, 1.10}, {780.0, 0.96}, {783.0, 0.54}, {788.0, 0.22}, {792.0, 0.065},
            {795.5, 0.00}, {801.7, 0.00},
            {802.0, 1.62}, {803.0, 1.66}, {824.0, 1.05}, {845.0, 0.52}, {861.0, 1.62},
            {868.0, 0.92}, {878.0, 1.08}, {885.0, 0.72}, {888.0, 0.42}, {891.0, 0.56},
            {892.0, 0.58}, {893.0, 0.44}, {896.0, 0.085}, {900.0, 0.09}, {912.0, 0.09}, {925.0, 0.085}, {930.0, 0.08},
        }, fi_float)
        local fill_gain = sample_curve({
            {777.0, 1.05}, {780.0, 1.12}, {788.0, 0.22}, {792.0, 0.065},
            {795.5, 0.03}, {801.7, 0.03},
            {802.0, 2.35}, {803.0, 2.40}, {824.0, 1.45}, {845.0, 0.90}, {861.0, 2.75},
            {868.0, 1.05}, {878.0, 0.72}, {885.0, 0.46}, {888.0, 0.88}, {891.0, 1.06},
            {892.0, 1.08}, {893.0, 0.80}, {896.0, 0.095}, {900.0, 0.38}, {912.0, 0.48}, {925.0, 0.66}, {930.0, 0.52},
        }, fi_float)
        local t = M_K.ft
        local f = math.floor(t)
        local voltage = M_FLICK[math.floor(t + 0.5)] or 0
        if not ConceptLoop.forced_hold then
            voltage = lerp(M_FLICK[f] or 0, M_FLICK[f + 1] or 0, t - f)
        end
        local m_fk = fi_float >= 802 and 2.0 ^ voltage or 1
        local early = 1.0 - smoothstep((fi_float - 845.0) / 11.0)
        m_fk = m_fk * sample_curve({
            {777,0.09},{779,0.12},{782,0.56},{790,0.52},{795,0.82},{799,1.8371},
            {802,2.9852},{803,2.6825},{804,1.6344},{805,0.7757},{806,0.7389},{810,0.6497},
            {814,0.9691},{816,0.0286},{822,0.0309},{823,1.6029},{824,1.6054},{826,0.8877},
            {830,1.3037},{831,0.9084},{835,1.4702},{839,1.2327},{842,1.1167},{844,1.0089},
            {848,0.8838},{852,0.9162},{855,1.102},{857,0.9642},{858,1.0109},{859,0.8889},
            {860,1.0344},{861,0.9945},{862,1.0673},{863,0.7567},{868,0.6142},{869,0.4794},
            {870,1.0656},{871,0.8682},{874,0.7285},{876,0.9346},{878,1.0451},{881,0.931},
            {882,1.3251},{884,1.0381},{885,1.1039},{886,0.9848},{887,0.9955},{888,1.0756},
            {889,1.07},{890,0.9394},{891,1.0087},{892,0.9989},{893,1.0286},{895,0.9476},
            {896,0.973},{898,0.9538},{901,1.0021},{906,1},
        }, M_K.ft)
        if not ConceptLoop.forced_hold then
            if t >= 802.5 and t < 804.6 then
                m_fk = m_fk * lerp(0.08, 1, smoothstep((t - 802.5) / 2.1))
            end
        end
        key_gain = key_gain * m_fk
        fill_gain = fill_gain * m_fk
        local amb_gain = sample_curve({
            {777,0.008},{780,0.006},{792,0.0012},{795.5,0.0003},{799,0.0003},{801.7,0.0003},
            {802,0.0036},{803,0.0034},{824,0.005},{845,0.006},{861,0.0046},{868,0.007},
            {878,0.008},{885,0.0095},{892,0.011},{896,0.0044},{900,0.005},{906,0.0044},
            {912,0.0038},{925,0.0028},{930,0.0026},
        }, fi_float)
        local ev_1c = sample_curve({
            {777.0, -2.65}, {780.0, -2.80}, {788.0, -3.90}, {792.0, -4.55},
            {795.5, -4.85}, {801.7, -4.85},
            {802.0, -2.28}, {803.0, -2.28}, {824.0, -2.50}, {845.0, -2.40}, {861.0, -1.80},
            {868.0, -2.35}, {878.0, -2.40}, {885.0, -2.80}, {888.0, -2.48}, {891.0, -2.35},
            {892.0, -2.28}, {893.0, -2.46}, {896.0, -3.28}, {900.0, -3.62}, {912.0, -3.82}, {925.0, -3.92}, {930.0, -4.15},
        }, fi_float)
        if fi_float >= 802.0 then ev_1c = ev_1c + m_ev_fix(M_K.ft) end
        ev_1c = ev_1c + sample_curve(M_HEAD_EV, fi_float)
        if not ConceptLoop.forced_hold then
            if t >= 802.5 and t < 804.65 then
                ev_1c = lerp(-6.45, ev_1c, smoothstep((t - 802.5) / 2.15))
            end
        end
        local cool_t = sample_curve({
            {777.0, 0.05}, {780.0, 0.06}, {792.0, 0.20}, {801.7, 0.35},
            {802.0, 0.06}, {803.0, 0.06}, {824.0, 0.14}, {845.0, 0.70}, {861.0, 0.06},
            {868.0, 0.12}, {878.0, 0.24}, {885.0, 0.14}, {888.0, 0.08}, {892.0, 0.02},
            {893.0, 0.18}, {896.0, 0.56}, {900.0, 0.72}, {912.0, 0.80}, {925.0, 0.88}, {930.0, 0.90},
        }, fi_float)
        if fi_float >= 802.0 then
            cool_t = clamp(cool_t + lerp(m_tab(M_COOL_FIX, M_K.ft), 0.17, early), -0.4, 1.0)
        end
        local kr = lerp(1.00, 0.80, cool_t)
        local kg = lerp(0.97, 0.94, cool_t)
        local kb = lerp(0.89, 1.06, cool_t)
        local lx = hx - lerp(lerp(0.16, 0.52, lift_w), 0.44, w892)
        local ly = lerp(lerp(1.05, 1.38, lift_w), 1.16, w892)
        local lz = hz + lerp(0.06, -0.02, lift_w)
        local m_back = 0.0
        lx = lerp(lx, hx + M_BACK_X, m_back)
        ly = lerp(ly, M_BACK_Y, m_back)
        local m_e = (fi_float >= 802.0) and (1.0 - smoothstep((fi_float - 879.0) / 5.0)) or 0.0
        lx = lerp(lx, hx + M_K.dx, m_e)
        ly = lerp(ly, M_K.y, m_e)
        lz = lerp(lz, hz + M_K.dz, m_e)
        local aim_y_off = lerp(lerp(0.12, 0.02, lift_w), -0.08, w892)
        local aim_z_off = lerp(0.06, 0.04, w892)
        local m_l = (fi_float >= 802.0 and M_K.d2 > 0.0) and smoothstep((fi_float - 881.0) / 4.0) or 0.0
        local thx, thy, thz = hx, hy, hz
        local late_rng = 0.0
        local m_sp_cone, m_sp_inner = M_K.c2, M_K.i2
        if m_l > 0.0 then
            thx, thy, thz = m_headw(fi_float)
            thx, thy, thz = thx + carry_x, thy + carry_y, thz + carry_z
            local m_ke = M_K.ft > 915.5
            local m_kc = m_ke and smoothstep((M_K.ft - 929.0) / 3.5) or 0.0
            local vx, vy, vz = thx - (m_ke and lerp(0.30, -0.15, m_kc) or 0.35), thy - (m_ke and lerp(1.60, 1.95, m_kc) or 1.65), thz - (m_ke and lerp(6.85, 6.36, m_kc) or 6.15)
            local vl = math.max(math.sqrt(vx * vx + vy * vy + vz * vz), 1e-4)
            local m_sp = smoothstep((fi_float - 882.0) / 3.0) * (1.0 - smoothstep((fi_float - 890.5) / 2.0))
            local d2 = lerp(M_K.d2, M_SP.d, m_sp)
            m_sp_cone, m_sp_inner = lerp(M_K.c2, M_SP.c, m_sp), lerp(M_K.i2, M_SP.i, m_sp)
            if m_ke then d2 = 0.95; m_sp_cone, m_sp_inner = lerp(16.0, 8.0, m_kc), lerp(5.0, 3.0, m_kc) end
            lx = lerp(lx, thx - vx / vl * d2, m_l)
            ly = lerp(ly, thy - vy / vl * d2 + M_K.h2, m_l)
            lz = lerp(lz, thz - vz / vl * d2, m_l)
            local rake = m_l * (1.0 - smoothstep((fi_float - 897.0) / 7.0))
            lx, ly, lz = lx - 0.012 * rake, ly - 0.142 * rake, lz - 0.15 * rake
            late_rng = lerp(M_K.r2, M_SP.r, m_sp) * math.sqrt((lx - thx) ^ 2 + (ly - thy) ^ 2 + (lz - thz) ^ 2)
            if m_ke then late_rng = 1.30 * 0.95; kr, kg, kb = 1.00, 0.95, 0.86; thz = thz + lerp(0.05, -0.03, m_kc) end
        end
        local graze = smoothstep((fi_float - 852.0) / 4.0) * (1.0 - smoothstep((fi_float - 869.0) / 6.0))
        lx, ly, lz = lx - 0.019 * graze, ly - 0.043 * graze, lz + 0.042 * graze
        local lift_edge = smoothstep((fi_float - 848.0) / 8.0) * (1.0 - smoothstep((fi_float - 863.0) / 8.0))
        lx, ly, lz = lx + 0.017 * lift_edge, ly - 0.018 * lift_edge, lz + 0.008 * lift_edge
        lx = lx + sample_curve({{795,0},{803,0.037},{824,0.029},{843,0.0},{854,-0.003},{861,-0.024},
            {870,-0.009},{878,0.0},{884,0.008},{889,0.014},{896,0.016},{902,0.010},{911,0}}, fi_float)
        ly = ly + sample_curve({{795,0},{803,-0.030},{824,-0.011},{843,0.002},{857,0.0},{870,0.004},
            {878,0.011},{884,0.034},{889,0.056},{893,0.044},{896,0.033},{902,0.023},{911,0}}, fi_float)
        lz = lz + sample_curve({{795,0},{803,0.022},{824,0.009},{843,0.002},{854,0.011},{862,0.011},
            {870,0.004},{880,0.004},{891,0.021},{896,0.005},{902,-0.017},{911,0}}, fi_float)
        local m_low = (M_K.ft > 868.5) and 1.0 - smoothstep((M_K.ft - 886.5) / 2.5) or 0.0
        lx, ly, lz = lerp(lx, M_K.LOW.x, m_low), lerp(ly, M_K.LOW.y, m_low), lerp(lz, M_K.LOW.z, m_low)
        StageScene.SetLightPos("L_door2_room", lx, ly, lz)
        if fi_float <= 795.0 then
            StageScene.SetLightAim("L_door2_room", (hx - 0.02) - lx, (hy + aim_y_off) - ly, (hz + 0.02) - lz,
                                   124.0, 32.0, 3.20)
        else
            local cone = lerp(lerp(lerp(lerp(82.0, 62.0, lift_w), M_K.c3, w892), M_K.cone, m_e), m_sp_cone, m_l)
            local core = lerp(lerp(lerp(lerp(46.0, 32.0, lift_w), M_K.i3, w892), M_K.inner, m_e), m_sp_inner, m_l)
            cone, core = lerp(cone, M_K.LOW.cone, m_low), lerp(core, M_K.LOW.core, m_low)
            local open = smoothstep((M_K.far or 0.0) / 0.45) * (1.0 - m_low)
            local wide, soft = lerp(cone, math.max(cone, 118.0), open), lerp(core, core * 0.55, open)
            M_K.room_k = M_K.omega(wide, soft) / M_K.omega(cone, core)
            StageScene.SetLightAim("L_door2_room",
                                   lerp((hx - 0.02) - lx, thx - lx, m_l), lerp((hy + aim_y_off) - ly, thy - ly, m_l) + 0.16 * m_low, lerp((hz + aim_z_off) - lz, thz - lz, m_l),
                                   wide, soft,
                                   lerp((1.0 + 0.7 * open * w892) * lerp(math.max(lerp(lerp(1.68, 2.35, lift_w), 1.38, w892), 4.2 * m_back, m_e * lerp(M_K.rng, 3.2, smoothstep((M_K.ft - 862.5) / 1.5)) * math.sqrt((lx - hx) ^ 2 + (ly - hy) ^ 2 + (lz - hz) ^ 2)), late_rng, m_l), 2.6, m_low))
        end
        local room_base_lm = lerp(lerp(210.0, 640.0, lift_w), 1010.0, w892)
        room_base_lm = room_base_lm * (1.0 + M_BACK_GAIN * m_back) * lerp(1.0, M_K.lm, m_e) * lerp(1.0, M_K.lm2, m_l)
        if M_K.ft > 906.5 then room_base_lm = room_base_lm * 2.0 ^ (M_K.END_FIG[math.floor(M_K.ft + 0.5)] or 0.0) * ((M_K.ft > 915.5) and ((M_K.ft < 935.5) and 40.0 or 0.0) or 1.0) end
        room_base_lm = room_base_lm * sample_curve({
            {802,0.9101},{804,0.8315},{813,1.0323},{822,1.5343},{824,1.488},{829,1.023},
            {830.5,0.8458},{835,0.7629},{842,0.7505},{844,0.7746},{851,0.9323},{854,1.0423},
            {857,0.9059},{858,0.9197},{859,0.8829},{860,0.8695},{860.5,0.8324},{861,0.8863},
            {866,0.9366},{867,0.9671},{868,1.1413},{869,1.3743},{870,0.8553},{874,0.7102},
            {878,0.6971},{881,0.6586},{882,0.8036},{884,0.826},{886,0.7669},{888,0.8775},
            {889,0.8864},{890,0.9096},{891,0.8092},{892,0.8322},{893,0.7842},{894,0.8612},
            {896,0.9103},{898,0.9353},{904,0.8789},{910,1},
        }, fi_float)
        StageScene.SetLight("L_door2_room", key_gain > 0.01, M_K.fit("room") * room_base_lm * (M_K.room_k or 1.0) * key_gain * lerp(1.0, M_SP.lm, smoothstep((fi_float - 882.0) / 3.0) * (1.0 - smoothstep((fi_float - 890.5) / 2.0))) / lerp(1.0, M_FLK, smoothstep((fi_float - 882.0) / 3.0) * (1.0 - smoothstep((fi_float - 890.5) / 2.0))), kr, kg, kb)
        local w_m861 = math.exp(-((fi_float - 861.0) / 3.8) ^ 2)
        if show_fig then
            w_m861 = w_m861 + 0.67 * early + 0.29 * math.exp(-((fi_float - 869.0) / 1.3) ^ 2)
        end
        local w_m892 = math.exp(-((fi_float - 892.0) / 1.3) ^ 2)
        local m_key_w = math.max(w_m861, w_m892)
        if m_key_w > 0.05 and show_fig then
            local use_892 = (w_m892 >= w_m861)
            local mx, my, mz = m_headw(fi_float)
            local ox = use_892 and -0.101 or -0.144
            local oy = use_892 and  0.238 or  0.214
            local oz = use_892 and  0.027 or -0.052
            local mlm = (use_892 and (w_m892 * 306.0) or (w_m861 * 120.0)) * m_fk
            mlm = mlm * sample_curve({
                {799,1},{802,1.229},{804,1.07},{819,1.011},{824,1.284},{830.5,1.116},
                {835,1.318},{843,1.182},{848,1.26},{854,1.045},{860.5,1.133},{862,0.898},
                {892,0.977},{894,1.236},{896,1.028},{906,1},
            }, fi_float)
            StageScene.SetLightPos("L_ambush_flash", mx + ox, my + oy, mz + oz)
            StageScene.SetLightAim("L_ambush_flash", -ox, -oy, -oz, 0.0, 0.0, 0.36)
            StageScene.SetLight("L_ambush_flash", true, mlm, 1.00, 0.94, 0.82)
        else
            StageScene.SetLight("L_ambush_flash", false, 0.0, 1.0, 1.0, 1.0)
        end
        local flr_fix = 2.0 ^ lerp(sample_curve({
            {802,0.05},{805,-1.21},{816,-1.24},{823,-1.10},{824,-0.95},{828,-0.95},
            {835,-0.92},{844,0.18},{850,0.75},{853,1.64},{856,2.56},
        }, M_K.ft), m_floor_fix(M_K.ft), smoothstep((M_K.ft - 853.0) / 4.0)) * (M_K.hs(6) or 1.0)
        local m_gl = 0.0
        local m_hang = M_K.ft and M_K.ft > 878.0 and M_K.ft < 891.0
        if lift_w <= 0.15 or m_hang then
            local floor_warm_k = (m_hang and (1.0 - smoothstep((M_K.ft - 889.5) / 1.5)) or (1.0 - lift_w / 0.15)) * key_gain * lerp(1.0, 0.12, cool_t)
            if fi_float <= 795.0 then
                StageScene.SetLightPos("L_door2_front", 1.82, 0.72, 6.28)
                StageScene.SetLightAim("L_door2_front", -0.18, -0.96, -0.06, 162.0, 42.0, 2.80)
                StageScene.SetLight("L_door2_front", floor_warm_k > 0.02, 1380.0 * floor_warm_k, 1.00, 0.90, 0.76)
            else
                local flr_base_lm = sample_curve({{802.0, 1440.0}, {803.0, 1440.0}, {861.0, 1580.0}, {878.0, 800.0}, {892.0, 800.0}}, fi_float)
                local fhx, fhy, fhz = m_headw(fi_float)
                local shift = smoothstep((fi_float - 862.0) / 7.0)
                flr_base_lm = flr_base_lm * (0.45 + 0.23 * shift + 0.31 * early)
                local over = smoothstep((M_K.ft - 863.0) / 3.0)
                local face = 1.0 - smoothstep((M_K.ft - 838.0) / 12.0)
                local m_bl = smoothstep((M_K.ft - 850.0) / 8.0) * (1.0 - over)
                StageScene.SetLightPos("L_door2_front", fhx + lerp(-0.50, 0.05 + 0.10 * smoothstep((M_K.ft - 874.0) / 4.0), over), lerp(0.80, math.max(0.60, fhy + 0.42), over), fhz + lerp(lerp(-0.30, -0.27, face), -0.12, over))
                StageScene.SetLightAim("L_door2_front", lerp(lerp(0.10, 0.24, face), -0.20 - 0.14 * smoothstep((M_K.ft - 874.0) / 4.0), over), -1.00, lerp(0.06, 0.10, over), 74.0 + 6.0 * face + 36.0 * over, 22.0 + 14.0 * face - 2.0 * over - 10.0 * m_bl, lerp(1.60, 1.40, over) + math.max(0.0, fhy - 0.18))
                local open = smoothstep((M_K.far or 0.0) / 0.45)
                local wide_k = lerp(1.0, sample_curve({{846, 1.0}, {853, 0.40}, {858, 0.30}, {861, 0.40}, {864, 0.60}, {868, 1.7}, {877, 1.6}, {884, 1.1}, {890, 1.0}}, M_K.ft), open)
                StageScene.SetLight("L_door2_front", floor_warm_k > 0.02, flr_base_lm * lerp(1.0, 0.30, over) * floor_warm_k * M_K.floor * flr_fix * wide_k * M_K.fit("front"), 1.00,
                                    lerp(0.74, 0.80, open) - 0.09 * m_bl, lerp(0.48, 0.62, open) - 0.07 * m_bl)
                if M_K.ft > 863.5 and M_K.ft < 890.5 then
                    local bx, by, bz = sample_curve(M_K.BOARDS.x, M_K.ft), sample_curve(M_K.BOARDS.y, M_K.ft), sample_curve(M_K.BOARDS.z, M_K.ft)
                    StageScene.SetLightPos("L_door2_front", bx, by, bz)
                    StageScene.SetLightAim("L_door2_front", M_K.BOARDS.ax - bx, -by, M_K.BOARDS.az - bz, M_K.BOARDS.outer, M_K.BOARDS.inner, 1.8)
                    local bw = smoothstep((M_K.ft - 870.5) / 2.0)
                    StageScene.SetLight("L_door2_front", true, M_K.BOARDS.lm * M_K.fit("front"), 1.00, lerp(0.91, 1.00, bw), lerp(0.78, 0.92, bw))
                end
                m_gl = M_K.gloss * floor_warm_k * (1.0 - smoothstep((fi_float - 882.0) / 4.0))
                StageScene.SetLightPos("L_1c_gloss", fhx + 0.30, 1.70, fhz + 0.02)
                StageScene.SetLightAim("L_1c_gloss", -0.20, -0.96, 0.0, 150.0, 90.0, 4.0)
            end
        elseif w892 > 0.05 then
            local w885_flr = clamp(1.0 - (fi_float - 884.0) / 7.0, 0.0, 1.0)
            if w885_flr > 0.15 then
                StageScene.SetLightPos("L_door2_front", 1.62, 0.56, 6.12)
                StageScene.SetLightAim("L_door2_front", 0.06, -0.98, 0.02, 102.0, 54.0, 1.85)
                StageScene.SetLight("L_door2_front", true, 1000.0 * w885_flr * key_gain * flr_fix, 1.00, 0.92, 0.78)
            else
                local open = smoothstep((M_K.far or 0.0) / 0.45)
                StageScene.SetLightPos("L_door2_front", lerp(1.48, 1.40, open), lerp(0.36, 1.20, open), lerp(6.32, 6.20, open))
                StageScene.SetLightAim("L_door2_front", lerp(0.0, -0.10, open), -1.00, 0.0, lerp(158.0, 96.0, open), lerp(118.0, 20.0, open), 2.55)
                StageScene.SetLight("L_door2_front", key_gain > 0.01, lerp(3200.0, 330.0, open) * w892 * key_gain, lerp(0.44, 1.0, open), lerp(0.68, 0.84, open), lerp(1.00, 0.62, open))
            end
        else
            local f_lm = (18.0 * lift_w * key_gain * (1.0 - w892) + M_K.flate * smoothstep((fi_float - 898.0) / 5.0)) * flr_fix
            StageScene.SetLightPos("L_door2_front", hx + 0.34, 0.60, hz + 0.14)
            StageScene.SetLightAim("L_door2_front", -0.25, -0.95, -0.15, 110.0, 60.0, 2.50)
            StageScene.SetLight("L_door2_front", f_lm > 0.5 and key_gain > 0.01, f_lm, 0.80, 0.90, 1.00)
        end
        if M_K.ft and M_K.ft > 934.5 and M_K.ft < 935.5 then
            StageScene.SetLightPos("L_door2_front", 2.00, 0.50, 5.95)
            StageScene.SetLightAim("L_door2_front", 0.0, -1.00, 0.0, 60.0, 36.0, 0.90)
            StageScene.SetLight("L_door2_front", true, M_K.flash_floor * 2.0 ^ (-ev_1c), 1.00, 0.72, 0.42)
        end
        local sheen = sample_curve({
            {797,0},{803,20},{810,10},{824,52},{835,21},{844,0},
            {849,36},{852,58},{857,193},{859,137},{861,144},{864,80},
            {867,0},
        }, fi_float)
        local cuff_bounce = sample_curve({
            {798,0},{802,32},{804,30},{806,6},{809,0},{820,0},{823,54},
            {824,66},{827,22},{830,3},{835,6},{839,0},{843,0},
        }, fi_float)
        if show_fig and cuff_bounce > 0.1 then
            local gx, gy, gz = m_headw(fi_float)
            StageScene.SetLightPos("L_1c_sheen", gx - 0.185, gy + 0.15, gz + 0.235)
            StageScene.SetLightAim("L_1c_sheen", 0.134, -0.111, -0.034, 47.0, 12.0, 0.37)
            StageScene.SetLightScales("L_1c_sheen", 0.25, 1.0)
            StageScene.SetLight("L_1c_sheen", true, cuff_bounce * m_fk, 1.0, 0.91, 0.76)
        elseif show_fig and fi_float > 867.0 and fi_float < 887.0 then
            local gx, gy, gz = m_headw(fi_float)
            local lift = smoothstep((fi_float - 869.0) / 6.0)
            local turn = smoothstep((fi_float - 878.0) / 7.0)
            local edge = sample_curve({
                {867,0},{869,0.53},{870,0.36},{874,0.43},{876,2.10},
                {878,4.12},{880,0.68},{881,1.82},{883,0.65},{885,1.29},{887,0},
            }, fi_float)
            local dx = -0.099 + 0.030 * turn
            local dy = 0.012 - 0.026 * turn
            local dz = 0.048 + 0.043 * turn
            StageScene.SetLightPos("L_1c_sheen",
                gx - 0.058 - 0.021 * lift + 0.006 * turn + dx,
                gy + 0.083 - 0.013 * lift - 0.003 * turn + dy,
                gz + 0.084 - 0.005 * lift + 0.017 * turn + dz)
            StageScene.SetLightAim("L_1c_sheen", -dx, -dy, -dz, 16.0 + 5.0 * turn, 8.0, 0.33)
            StageScene.SetLightScales("L_1c_sheen", 0.51, 1.0)
            StageScene.SetLight("L_1c_sheen", true, edge * m_fk, 1.0, 0.89, 0.68)
        elseif show_fig and fi_float >= 893.6 and fi_float < 898.0 then
            local gx, gy, gz = m_headw(fi_float)
            local tail = sample_curve({{893.6,0},{894,0.62},{895,0.55},{896,0.24},{897.8,0}}, fi_float)
            StageScene.SetLightPos("L_1c_sheen", gx - 0.120, gy + 0.182, gz + 0.055)
            StageScene.SetLightAim("L_1c_sheen", 0.084, -0.132, -0.082, 15.0, 6.45, 0.48)
            StageScene.SetLightScales("L_1c_sheen", 1.0, 0.60)
            StageScene.SetLight("L_1c_sheen", true, tail * m_fk, 1.0, 0.96, 0.80)
        elseif show_fig and fi_float >= 887.0 and fi_float < 893.6 then
            local gx, gy, gz = m_headw(fi_float)
            local turn = smoothstep((fi_float - 888.0) / 4.0)
            local edge = sample_curve({{887,0},{888,0.48},{890,0.24},{891,1.18},
                                       {892,1.30},{893,1.21},{893.6,0}}, fi_float)
            StageScene.SetLightPos("L_1c_sheen", gx - 0.104 + 0.013 * turn,
                gy - 0.114 + 0.005 * turn, gz - 0.006 + 0.009 * turn)
            StageScene.SetLightAim("L_1c_sheen", 0.054, 0.037, 0.012, 19.0, 9.0, 0.231)
            StageScene.SetLightScales("L_1c_sheen", 0.24, 1.0)
            StageScene.SetLight("L_1c_sheen", true, edge * m_fk, 1.0, 0.92, 0.74)
        elseif show_fig and sheen > 0.1 then
            local gx, gy, gz = m_headw(fi_float)
            StageScene.SetLightPos("L_1c_sheen", gx - 0.22, gy + 0.255, gz + 0.052)
            StageScene.SetLightAim("L_1c_sheen", 0.168, -0.179, -0.021, 42.0, 9.5, 0.50)
            StageScene.SetLightScales("L_1c_sheen", 1.0, 0.0)
            StageScene.SetLight("L_1c_sheen", true, sheen * m_fk, 1.0, 0.86, 0.61)
        else
            StageScene.SetLight("L_1c_sheen", false, 0.0, 1.0, 1.0, 1.0)
        end
        local catchlight = sample_curve({
            {802,0},{821,0.4242},{824,0.4749},{830.5,0.4774},{835,0.4479},{842,0.3356},
            {844,0.3552},{848,0.3489},{851,0.265},{853,0.3625},{854,0.3887},{857,0.3256},
            {858,0.5834},{859,0.6858},{860,0.5451},{861,0.3542},{862,0.13},{867,0.1711},
            {868,0.4653},{869,0.4539},{870,0.617},{874,0.4847},{878,0.4901},{879,0.435},
            {882,0.6742},{884,0.9434},{886,0.7742},{887,0.6192},{888,0.441},{889,0.254},
            {890,0.1595},{891,1.477},{892,0.8585},{893,1.2784},{894,0.4733},{895,0.2702},
            {896,0},
        }, fi_float)
        catchlight = catchlight * smoothstep(m_fk / 0.25)
        if show_fig and catchlight > 0.01 then
            local gx, gy, gz = m_headw(fi_float)
            local turn = smoothstep((fi_float - 876.0) / 10.0)
            local dx = lerp(0.118, -0.162, turn)
            local dy = lerp(0.166,  0.211, turn)
            local dz = lerp(-0.139, 0.064, turn)
            local tilt = smoothstep((fi_float - 883.0) / 9.0)
            StageScene.SetLightPos("L_1c_glass", gx + dx - 0.022, gy + dy + 0.039, gz + dz - 0.023 + 0.029 * tilt)
            StageScene.SetLightAim("L_1c_glass", -dx, -dy, -dz, 24.0, 12.0, 0.52)
            StageScene.SetLightScales("L_1c_glass", 1.0, 0.0)
            StageScene.SetLight("L_1c_glass", true, catchlight, 1.0, 0.97, 0.87)
        elseif show_fig and M_K.ft > 917.5 and M_K.ft < 931.0 then
            local gx, gy, gz = m_headw(fi_float)
            local glint = sample_curve({
                {917.5,0},{918,2.6},{919,3.1},{920,4.0},{921,9.8},
                {922,3.6},{924,2.8},{926,3.2},{927,4.1},{929,2.4},{931,0},
            }, M_K.ft)
            StageScene.SetLightPos("L_1c_glass", gx + 0.053, gy + 0.255, gz + 0.046)
            StageScene.SetLightAim("L_1c_glass", -0.084, -0.194, -0.030, 9.0, 5.0, 0.43)
            StageScene.SetLightScales("L_1c_glass", 1.0, 0.0)
            StageScene.SetLight("L_1c_glass", true, glint, 1.0, 0.98, 0.95)
        else
            StageScene.SetLight("L_1c_glass", false, 0.0, 1.0, 1.0, 1.0)
        end
        if show_fig and fi_float > 858.0 and fi_float < 885.0 then
            local gx, gy, gz = m_headw(fi_float)
            local lean = smoothstep((fi_float - 869.0) / 7.0)
            local dx, dy, dz = -0.070 + 0.015 * lean, 0.203 - 0.008 * lean, -0.140 + 0.008 * lean
            local reflected = sample_curve({
                {858,0},{859,0.35},{860,0.80},{861,1.03},{862,0},{867,0},
                {868,0.50},{869,1.7},{870,1.08},{874,0.76},{878,2.30},{881,0.96},{885,0},
            }, fi_float)
            StageScene.SetLightPos("L_1c_return", gx + dx, gy + dy, gz + dz)
            StageScene.SetLightAim("L_1c_return", 0.003 - 0.009 * lean - dx, 0.061 - 0.010 * lean - dy,
                -0.018 - 0.011 * lean - dz, 13.0 + 2.0 * lean, 5.6, 0.48)
            StageScene.SetLightScales("L_1c_return", 1.0 - 0.06 * lean, 0.20 + 0.40 * lean)
            StageScene.SetLight("L_1c_return", true, reflected * m_fk, 1.0, 0.96, 0.80)
        elseif show_fig and fi_float >= 885.0 and fi_float < 898.0 then
            local gx, gy, gz = m_headw(fi_float)
            local turn = smoothstep((fi_float - 890.0) / 2.5)
            local dx, dy, dz = -0.084 + 0.030 * turn, 0.217 + 0.008 * turn, 0.076 - 0.022 * turn
            local level = sample_curve({
                {885,0},{886,0.52},{887,2.0},{888,5.2},{889,5.35},{891,4.1},
                {892,2.2},{893,1.62},{894,1.64},{895,1.12},{896,0.55},{898,0},
            }, fi_float)
            StageScene.SetLightPos("L_1c_return", gx + dx, gy + dy, gz + dz)
            StageScene.SetLightAim("L_1c_return", -0.060 + 0.007 * turn - dx, 0.035 + 0.004 * turn - dy,
                0.029 + 0.003 * turn - dz, 12.0 - turn, 5.0, 0.48)
            StageScene.SetLightScales("L_1c_return", 1.0, 0.04 + 0.16 * turn)
            StageScene.SetLight("L_1c_return", true, level * m_fk, 1.0, 0.96, 0.80)
        elseif show_fig and M_K.ft > 917.5 then
            local gx, gy, gz = m_headw(fi_float)
            local level = sample_curve({
                {917.5,0},{918,6.3},{920,3.94},{923,3.68},{925,4.37},
                {927,5.90},{929,3.81},{930,3.48},{931,0},{932,0.8},{933,0},{934,0},{935,2.95},{935.5,0},
            }, M_K.ft)
            StageScene.SetLightPos("L_1c_return", gx - 0.148, gy + 0.219, gz + 0.051)
            StageScene.SetLightAim("L_1c_return", 0.101, -0.168, -0.016, 19.0, 8.55, 0.49)
            StageScene.SetLightScales("L_1c_return", 1.0, 0.58)
            StageScene.SetLight("L_1c_return", level > 0.01, level, 1.0, 0.95, 0.85)
        else
            StageScene.SetLight("L_1c_return", false, 0.0, 1.0, 1.0, 1.0)
        end
        local low_gaze = smoothstep((fi_float - 831.0) / 7.0) * (1.0 - smoothstep((fi_float - 849.0) / 5.0))
        local lift_glass = sample_curve({
            {884,0.0},{887,0.22},{888,0.84},{889,0.89},{891,1.0},{893,1.0},
            {894,0.69},{895,0.16},{896,0.0},
        }, fi_float)
        StageScene.SetLightScales("L_ambush_flash", (1.0 - 0.79 * low_gaze) * sample_curve({
            {802,1.0},{839,0.96},{850,0.87},{861,0.84},{871,0.89},{884,0.98},
            {889,0.95},{891,1.08},{892,1.03},{893,0.99},{894,1.83},{896,1.0},
        }, fi_float), 1.0)
        StageScene.SetLightScales("L_door2_room", (1.0 - 0.86 * low_gaze - 0.99 * lift_glass) * sample_curve(M_K.END_GLOSS, M_K.ft), 1.0)
        StageScene.SetLightScales("L_door2_front", 1.0 - 0.71 * low_gaze, 1.0)
        local glint = sample_curve({{819,0},{824,132},{830,0},{865,0},{869,29},{872,15},{875,0}}, fi_float)
        local bounce = sample_curve({
            {836,0},{843,7},{847,5},{852,3},{857,5},{862,6},{866,0},
            {872,0},{878,10},{881,6},{884,15},{888,20},{889,12},{891,12},
            {892,13},{893,6},{894,4},{895,5},{896,0},
        }, fi_float)
        if show_fig and bounce > 0.1 then
            local gx, gy, gz = m_headw(fi_float)
            local turn = smoothstep((fi_float - 884.0) / 8.0)
            local dx, dy, dz = 0.048, 0.087, 0.060
            StageScene.SetLightPos("L_1c_gloss", gx + dx + lerp(-0.052, -0.008, turn),
                gy + dy + lerp(0.080, 0.037, turn), gz + dz + lerp(0.070, 0.116, turn))
            StageScene.SetLightAim("L_1c_gloss", -dx, -dy, -dz, 86.0, 12.0, 0.245)
            StageScene.SetLightScales("L_1c_gloss", 0.57, 1.0)
            StageScene.SetLight("L_1c_gloss", true, bounce * m_fk, 1.0, 0.86, 0.65)
        else
            if show_fig and glint > 0.1 then
                local gx, gy, gz = m_headw(fi_float)
                local dx, dy, dz = -0.20, 0.18, -0.11
                if fi_float > 840.0 then dx, dy, dz = -0.103, 0.194, -0.203 end
                StageScene.SetLightPos("L_1c_gloss", gx + dx, gy + dy, gz + dz)
                StageScene.SetLightAim("L_1c_gloss", -dx, -dy, -dz, 69.0, 46.0, 0.49)
                m_gl = glint * m_fk
            end
            StageScene.SetLightScales("L_1c_gloss", 1.0, 0.0)
            StageScene.SetLight("L_1c_gloss", m_gl > 1.0, m_gl, 1.0, 0.70, 0.38)
        end
        StageScene.SetLight("L_seg1_ambient", false, 0.0, 1.0, 1.0, 1.0)
        local fill_b_warm = sample_curve({
            {802.0, 1.04}, {803.0, 1.04}, {861.0, 0.88}, {885.0, 0.92},
            {892.0, 1.08}, {896.0, 0.94}, {900.0, 0.98}, {925.0, 0.96},
        }, fi_float)
        local m_nf = smoothstep((M_K.ft - 896.0) / 3.0)
        local m_fy, m_fz = lerp(lerp(1.08, 1.18, lift_w), 0.36, w892), lerp(6.28, 6.22, w892)
        local m_fu0, m_fp0 = lerp(138.0, 74.0, w892), lerp(92.0, 28.0, w892)
        local m_off = m_nf * (1.0 - smoothstep((M_K.ft - 908.5) / 2.0))
        m_fz = lerp(m_fz, 6.55, m_off)
        local m_fu, m_fp = lerp(m_fu0, lerp(46.0, 26.0, m_off), m_nf), lerp(m_fp0, lerp(30.0, 14.0, m_off), m_nf)
        local m_fo = M_K.omega(m_fu, m_fp) / M_K.omega(m_fu0, m_fp0)
        StageScene.SetLightPos("L_door2_p1c_fill", 0.14, m_fy, m_fz)
        StageScene.SetLightAim("L_door2_p1c_fill",
                               lerp(lerp(0.88, 0.94, w892), hx - 0.14, m_nf),
                               lerp(lerp(lerp(-0.26, -0.22, lift_w), -0.08, w892), hy - m_fy, m_nf),
                               lerp(lerp(-0.44, -0.02, w892), hz - m_fz, m_nf),
                               m_fu, m_fp,
                               lerp(3.10, 2.75, w892))
        local m_sh = smoothstep((fi_float - 862.0) / 4.0) * (1.0 - smoothstep((fi_float - 879.0) / 4.0))
        StageScene.SetLight("L_door2_p1c_fill", fill_gain > 0.01, m_fo * lerp(1.0, M_K.end_fill, smoothstep((M_K.ft - 915.0) / 2.0)) * lerp(2150.0, 615.0, w892) * fill_gain / lerp(1.0, M_FLK * M_FLF, smoothstep((fi_float - 882.0) / 3.0) * (1.0 - smoothstep((fi_float - 890.5) / 2.0))) * lerp(1.0, M_FILL_SH, m_sh) * lerp(1.0, M_K.fill, m_e) * lerp(1.0, M_K.f2, w892),
                            lerp(0.99, 0.74, cool_t),
                            lerp(0.99, 0.94, cool_t),
                            lerp(fill_b_warm * 1.04, 1.02, cool_t))
        if w892 > 0.01 and fill_gain > 0.01 then
            StageScene.SetLightPos("L_1g_slug_olive", 1.09, 0.25, 6.42)
            StageScene.SetLightAim("L_1g_slug_olive", 0.0, -1.0, 0.0, 0.0, 0.0, 0.65)
            StageScene.SetLight("L_1g_slug_olive", true, 6800.0 * lerp(1.0, 0.08, smoothstep((M_K.far or 0.0) / 0.45)) * w892 * fill_gain,
                                lerp(1.00, 0.80, cool_t),
                                lerp(0.96, 0.94, cool_t),
                                lerp(0.99, 1.00, cool_t))
        else
            StageScene.SetLight("L_1g_slug_olive", false, 0.0, 1.0, 1.0, 1.0)
        end
        local jamb_lm_key = sample_curve({
            {802.0, 0.0}, {803.0, 0.0}, {861.0, 0.0}, {885.0, 220.0},
            {892.0, 1800.0}, {896.0, 220.0}, {900.0, 0.0}, {925.0, 0.0},
        }, fi_float)
        jamb_lm_key = math.max(jamb_lm_key, sample_curve(M_JAMB, fi_float)) * 2.0 ^ m_jamb_fix(M_K.ft) * (m_end and math.max(m_fk, (M_K.ft > 930.5) and 0.03 or 0.30) or m_fk)
        if M_K.hs(1) then jamb_lm_key = jamb_lm_key * (1.0 - 0.6 * math.max(0.0, 1.0 - math.abs(M_K.ft - 804.0))) + 1100.0 * math.max(0.0, 1.0 - math.abs(M_K.ft - 803.0)) end
        local jamb_warm = (1.0 - smoothstep((fi_float - 896.0) / 6.0)) * lerp(1.0, 0.45, smoothstep(((M_K.ft or 0.0) - 882.0) / 2.0))
        if jamb_lm_key > 1.0 or M_K.hs(1) then
            local m_cl = m_end and smoothstep((M_K.ft - 929.0) / 3.0) * math.min(1.0, m_fk) or 0.0
            local m_sh = (m_end and M_K.ft > 929.5) and (1.0 - math.min(1.0, m_fk)) or 0.0
            local m_top = m_cl * (1.0 - smoothstep((M_K.ft - 935.4) / 0.4))
            local m_dlo = m_end and smoothstep((M_K.ft - 935.4) / 0.4) or 0.0
            local m_z = m_end and math.max(m_cl, smoothstep((M_K.ft - 914.0) / 3.5)) or 0.0
            local m_pd = m_end and smoothstep((M_K.ft - 914.0) / 3.5) * (1.0 - smoothstep((M_K.ft - 934.4) / 0.5)) or 0.0
            local m_wd = smoothstep((M_K.ft - 882.0) / 2.0) * (1.0 - smoothstep((M_K.ft - 896.0) / 2.0))
            StageScene.SetLightPos("L_door2_daylight", lerp(lerp(0.44, 0.00, m_sh), 0.45, m_pd), lerp(lerp(lerp(lerp(0.88, 1.30, m_top), 1.10, m_dlo), 0.88, m_sh), 1.30, m_pd), lerp(lerp(lerp(5.88, 6.42, m_z), 4.61, m_sh), 7.15, m_pd))
            StageScene.SetLightAim("L_door2_daylight", lerp(lerp(lerp(0.84, 1.00, m_z), 0.60, m_sh), 1.345, m_pd), lerp(lerp(lerp(-0.14, -0.30, m_top), -0.10, m_sh), -0.64, m_pd), lerp(lerp(lerp(0.50, 0.00, m_z), 0.80, m_sh), -1.13, m_pd), lerp(lerp(lerp(90.0, 156.0, M_K.far or 0.0), 156.0, m_wd), 50.0, m_pd), lerp(lerp(lerp(50.0, 34.0, M_K.far or 0.0), 120.0, m_wd), 30.0, m_pd), lerp(lerp(lerp(M_K.jrng, 3.0, m_cl), 4.0, m_sh), 4.0, m_pd))
            if M_K.ft and M_K.ft > 935.5 then
                local m_su = math.max(0.0, math.min(1.0, M_K.ft - 936.0))
                StageScene.SetLightPos("L_door2_daylight", lerp(-0.50, -0.20, m_su), lerp(1.60, 1.90, m_su), lerp(6.10, 5.90, m_su))
                StageScene.SetLightAim("L_door2_daylight", lerp(1.68, 1.38, m_su), lerp(-0.60, -1.00, m_su), lerp(0.40, 0.50, m_su), lerp(50.0, 40.0, m_su), lerp(30.0, 26.0, m_su), 4.0)
            end
            local m_jo = m_end and (1.0 - math.min(1.0, m_fk)) or 0.0
            local m_fw = (m_end and M_K.ft > 934.5 and m_fk > 2.0) and 1.0 or 0.0
            local m_slw = smoothstep((M_K.ft - 801.5) / 0.6) * (1.0 - smoothstep((M_K.ft - 934.4) / 0.5))
            local m_slc = lerp(1.0, M_K.slant_cut, smoothstep((M_K.ft - 898.0) / 6.0) * (1.0 - smoothstep((M_K.ft - 934.4) / 0.5)))
            StageScene.SetLightPos("L_door2_slant", 0.72, 2.02, 5.70)
            local m_mat = 1.0 - 0.95 * smoothstep((M_K.ft - 882.0) / 2.0) * (1.0 - smoothstep((M_K.ft - 900.0) / 2.0))
            StageScene.SetLightScales("L_door2_slant", m_mat, 1.0)
            StageScene.SetLightScales("L_door2_daylight", m_mat, 1.0)
            local m_nar = smoothstep((M_K.ft - 894.0) / 3.0)
            StageScene.SetLightAim("L_door2_slant", lerp(0.64, 0.95, m_nar), lerp(-1.25, -1.20, m_nar), lerp(0.67, 0.95, m_nar), lerp(80.0, 58.0, m_nar), lerp(40.0, 30.0, m_nar), 3.0)
            local m_hs, m_hc = M_K.hs(1), M_K.hs(2)
            if m_hs then
                StageScene.SetLight("L_door2_slant", true, M_K.slant * m_hs * lerp(1.0, 0.062, M_K.far or 0.0) * 2.0 ^ (-ev_1c), lerp(0.98, 0.36, m_hc), lerp(0.98, 0.71, m_hc), lerp(0.98, 1.38, m_hc))
            else
            StageScene.SetLight("L_door2_slant", m_slw > 0.01, M_K.slant * lerp(1.0, 0.13, M_K.far or 0.0) * m_slw * sample_curve(M_K.SLANT_K, M_K.ft) / ((M_K.ft > 910.5) and (M_K.END_LCON[math.floor(M_K.ft + 0.5)] or 1.0) or 1.0) * 2.0 ^ (-ev_1c) * math.max(math.min(1.0, m_fk), (m_end and M_K.ft > 930.5) and M_K.slant_out or (M_K.ft < 862.0) and 0.055 or 0.0) * ((m_end and m_fk < 0.5) and 1.25 or 1.0), ((m_end or M_K.ft < 862.0) and m_fk < 0.5) and 0.46 or 0.84, ((m_end or M_K.ft < 862.0) and m_fk < 0.5) and 0.80 or 0.99, ((m_end or M_K.ft < 862.0) and m_fk < 0.5) and 1.00 or 0.98)
            end
            jamb_lm_key = jamb_lm_key * m_slc
            local m_hp = M_K.hs(8)
            if m_hp then
                StageScene.SetLightPos("Light_Door2_InteriorWarm", 0.26, 1.15, 5.34)
                StageScene.SetLightAim("Light_Door2_InteriorWarm", 0.95, -0.22, 0.24, 104.0, 40.0, 1.35)
                StageScene.SetLightScales("Light_Door2_InteriorWarm", 0.0, 1.0)
                StageScene.SetLight("Light_Door2_InteriorWarm", true, m_hp * lerp(1.0, 0.32, M_K.far or 0.0) * 2.0 ^ (-ev_1c), 0.28, 0.62, 1.22)
            end
            StageScene.SetLightPos("L_door2_reveal", lerp(0.95, 1.22, m_pd), 1.00, lerp(6.45, 6.62, m_pd))
            StageScene.SetLightAim("L_door2_reveal", lerp(0.53, 0.0, m_pd), -0.7 * smoothstep((M_K.ft - 934.4) / 0.5), lerp(-0.85, -1.0, m_pd), lerp(80.0, 96.0, m_pd) + 30.0 * smoothstep((M_K.ft - 934.4) / 0.5), lerp(60.0, 70.0, m_pd), lerp(1.2, 1.3, m_pd) + 1.2 * smoothstep((M_K.ft - 934.4) / 0.5))
            local m_rv = smoothstep((M_K.ft - 801.5) / 0.6) * (1.0 - smoothstep((M_K.ft - 935.6) / 0.3))
            StageScene.SetLight("L_door2_reveal", m_rv > 0.01, M_K.reveal * lerp(1.0, 0.45, M_K.far or 0.0) * m_rv * (M_K.hs(7) or sample_curve(M_K.REVEAL_K, M_K.ft) * math.min(1.0, m_fk)) * 2.0 ^ (-ev_1c), lerp(1.0, 0.65, m_pd), 0.95, lerp(0.85, 1.25, m_pd))
            StageScene.SetLight("L_door2_daylight", true, jamb_lm_key * M_K.leaf_up * lerp(1.0, lerp(0.60, 0.27, smoothstep((M_K.ft - 885.0) / 3.0) * (1.0 - smoothstep((M_K.ft - 897.0) / 3.0))), smoothstep((M_K.far or 0.0) / 0.45)) * lerp(1.0, M_K.omega(156.0, 120.0) / M_K.omega(90.0, 50.0), m_wd * (1.0 - (M_K.far or 0.0))) * ((M_K.ft and M_K.ft > 935.5) and lerp(M_K.slam_lm0, M_K.slam_lm, math.max(0.0, math.min(1.0, M_K.ft - 936.0))) or 1.0),
                                lerp(1.0, 0.60, m_jo), lerp(lerp(lerp(0.97, 0.80, jamb_warm), 0.95, m_fw), 0.90, m_jo), lerp(lerp(lerp(0.98, 0.58, jamb_warm), 0.74, m_fw), 1.20, m_jo))
        else
            StageScene.SetLight("L_door2_daylight", false, 0.0, 1.0, 1.0, 1.0)
        end
        M_K.far = (ConceptLoop.forced_hold and 0.0) or (1.0 - 0.50 * smoothstep((StageScene.GetZoom() - 1.0) / 2.0) - 0.50 * smoothstep((StageScene.GetZoom() - 2.9) / 0.7))
        StageScene.SetBloom(lerp(0.36, 0.44, w892), lerp(1.85, 1.40, w892), lerp(1.80, 2.00, w892))
        local w_head_soft = smoothstep((fi_float - 795.0) / 6.0) * (1.0 - smoothstep((fi_float - 924.0) / 6.0))
        local w_dof_head = smoothstep((fi_float - 874.0) / 6.0) * (1.0 - smoothstep((fi_float - 898.0) / 6.0)) * w_head_soft
        local dof_pull = sample_curve({
            {874.0, 0.28}, {888.0, 0.38}, {892.0, 0.36}, {896.0, 0.18}, {900.0, 0.18},
        }, fi_float) * w_dof_head
        local dof_tx = lerp(hx + 0.42 * w892, 1.24, dof_pull)
        local dof_ty = lerp(hy - 0.10 * w892, 0.88, dof_pull)
        local dof_tz = lerp(hz, 6.38, dof_pull)
        local dof_ap_tgt = sample_curve({
            {874.0, 3.00}, {888.0, 2.75}, {892.0, 3.10}, {896.0, 3.50}, {900.0, 3.50},
        }, fi_float)
        StageScene.SetDofFocusTarget(true, dof_tx, dof_ty, dof_tz)
        StageScene.SetDof(
            true,
            2.15,
            lerp(lerp(2.10, 3.20, w892), dof_ap_tgt, w_dof_head) * (1.0 + 2.6 * M_K.far),
            50.0,
            false,
            lerp(1.6, lerp(lerp(5.2, 6.2, w892), 5.0, w_dof_head), smoothstep((M_K.ft - 896.0) / 5.0))
        )
        local shutter_hz = sample_curve({
            {795,42},{802,64},{842,72},{852,104},{866,112},{881,88},
            {889,116},{897,96},{910,65},{915,43},{920,24},{935,22},{939,26},
        }, fi_float)
        local mb_1c = 1.0 / shutter_hz
        StageScene.SetMotionBlur(mb_1c)
        StageScene.SetGiBoost(lerp(lerp(0.95, 0.72, lift_w), 0.20, w892))
        local fl_norm = clamp(fog_l, 0.0, 1.0)
        local black_cut = (fi_float >= 795.5 and fi_float <= 801.7)
        local soft_1c_base = sample_curve({
            {770.0, 0.44}, {780.0, 0.46}, {803.0, 0.36}, {861.0, 0.56},
            {880.0, 0.52}, {892.0, 0.46}, {900.0, 0.52}, {925.0, 0.48}, {939.0, 0.46},
        }, fi_float)
        local soft_1c_add = sample_curve({
            {795.0, 0.06}, {803.0, 0.08}, {861.0, 0.04}, {880.0, 0.06},
            {888.0, 0.08}, {892.0, 0.04}, {896.0, 0.04}, {905.0, 0.06}, {930.0, 0.06},
        }, fi_float)
        local soft_1c = (soft_1c_base + soft_1c_add * w_head_soft) * lerp(1.0, M_K.soft * sample_curve(M_SOFT, fi_float), w_head_soft)
        local in_beam = smoothstep((fi_float - 799.0) / 5.0) * (1.0 - smoothstep((fi_float - 898.0) / 11.0))
        local halo = sample_curve({
            {799,0.0},{806,0.68},{824,1.0},{844,0.52},{857,0.33},{862,0.37},
            {870,0.58},{878,0.50},{884,0.62},{888,1.0},{891,0.90},{894,0.48},{899,0.61},{908,0.0},
        }, fi_float)
        local focus = sample_curve({
            {797,1.0},{803,0.87},{814,0.89},{824,0.86},{830,1.0},{844,0.94},
            {850,0.88},{856,0.85},{858,0.82},{860,0.93},{861,0.81},{869,0.83},
            {874,0.86},{881,0.91},{884,1.0},
        }, fi_float)
        focus = focus * sample_curve({
            {799,1},{802,1.139},{805,1.061},{819,1.016},{822,1.13},{829,1.121},
            {835,1.033},{843,1.033},{857,1.139},{876,1.139},{882,1.096},{886,1.139},
            {890,1.11},{895,1.139},{906,1},
        }, fi_float)
        soft_1c = soft_1c * (1.0 + 0.36 * in_beam) * focus
        if M_K.ft > 901.0 then soft_1c = soft_1c * sample_curve(M_K.END_SOFT, M_K.ft) end
        StageScene.SetLens(lerp(0.95, 1.00, w892), lerp(0.22, 0.00, w892), soft_1c * 0.616 * lerp(1.0, 0.22, M_K.far))
        if black_cut then
            StageScene.SetFilmicGrade(0.88, 0.92, 0.30, 0.98, 0.86, 0.94, 1.06, 0.98, 0.99, 1.02, 0.008, 0.012, 0.018)
            StageScene.SetHaze(0.0, 0.50, 0.35, 7.0, 0.0, 1.0, 1.0, 1.0)
        else
            local lift_scale = sample_curve({
                {777.0, 0.65}, {803.0, 0.45}, {861.0, 0.65}, {885.0, 1.25},
                {892.0, 1.25}, {896.0, 1.50}, {900.0, 1.05}, {925.0, 0.72},
            }, fi_float)
            local head_lift_k = sample_curve({
                {795.0, 0.00}, {803.0, 0.06}, {861.0, 0.16}, {878.0, 0.65},
                {888.0, 1.00}, {892.0, 1.00}, {896.0, 0.25}, {905.0, 0.12},
                {925.0, 0.12}, {930.0, 0.00},
            }, fi_float) * w_head_soft
            local w896_lift = math.exp(-((fi_float - 896.0) / 1.4) ^ 2)
            head_lift_k = math.max(head_lift_k, M_K.lift * w_head_soft * (1.0 - smoothstep((fi_float - 887.0) / 6.0)))
            local lift_r = 0.014 * lift_scale + 0.030 * w896_lift + 0.031 * head_lift_k * M_K.liftk
            local lift_g = 0.030 * lift_scale + 0.012 * w896_lift + 0.045 * head_lift_k * M_K.liftk
            local lift_b = 0.060 * lift_scale - 0.009 * w896_lift + 0.057 * head_lift_k * M_K.liftk
            local m_lk = 2.0 ^ m_tab(M_LIFT_FIX, M_K.ft)
            m_lk = m_lk * lerp(1.0, 0.34, M_K.far) * (M_K.hs(5) or 1.0)
            lift_r = lift_r * m_lk; lift_g = lift_g * m_lk; lift_b = lift_b * m_lk
            local w_glint = smoothstep((fi_float - 852.0) / 6.0) * (1.0 - smoothstep((fi_float - 895.0) / 5.0))
            local w803_warm = 0.25 * clamp(1.0 - math.abs(fi_float - 803.0) / 8.0, 0.0, 1.0)
            local mid_gamma_1c_tgt = lerp(0.838, 0.815, smoothstep((fi_float - 889.0) / 3.0))
            local mid_gamma_1c = lerp(lerp(lerp(0.96, 0.99, w_glint), 0.98, cool_t), mid_gamma_1c_tgt, head_lift_k)
            local contrast = sample_curve({
                {795,1},{798,0.9749},{803,0.8943},{804,0.8908},{805,0.9071},{809.5,0.9089},
                {813,0.8905},{814,0.9002},{819,0.9128},{822,0.8132},{824,0.823},{825,0.8382},
                {829,0.8447},{830.5,0.8562},{835,0.8723},{850,0.8809},{857,0.902},{860.5,0.9198},
                {862,0.9078},{868,0.8736},{871,0.8782},{876,0.8926},{885,0.8743},{888,0.8867},
                {889,0.9055},{890,0.9427},{891,0.9189},{892,0.9198},{894,0.9106},{896,0.8849},
                {900,0.8593},{901,0.8624},{902,0.8741},{906,0.9484},{910,1},
            }, fi_float)
            mid_gamma_1c = mid_gamma_1c * sample_curve({
                {801,1.042},{804,1.048},{812,0.967},{824,0.97},{833,0.958},{844,0.967},{850,0.957},
                {857,0.97},{860,1.033},{861,1.055},{862,1.035},{869,1.051},{870,1.007},{871,0.976},
                {878,1.0},{884,0.975},{888,1.013},{889,1.012},{892,0.971},{893,0.951},{896,0.92},
                {900,0.906},{901,0.911},{910,1.0},
            }, fi_float)
            local fog_lift = (1.0 + 0.27 * halo) * sample_curve({
                {795,1.0},{803,1.517},{806,0.944},{814,1.046},{815,0.498},{822,0.565},{823,1.282},
                {824,1.261},{826,1.126},{836,1.112},{839,1.138},{845,1.204},{856,1.317},{861,1.29},
                {866,1.072},{871,0.998},{878,1.062},{881,1.055},{889,1.335},{892,1.271},{894,1.148},
                {899,1.161},{906,1.0},
            }, fi_float)
            local first_flash = sample_curve({
                {798,0},{802,1.0},{805,0.57},{814,0.28},{824,0.58},{830,0.0},
            }, fi_float)
            contrast = contrast * (1.0 + 0.064 * first_flash)
            mid_gamma_1c = mid_gamma_1c * (1.0 + 0.03 * first_flash)
            fog_lift = fog_lift * (1.0 + 0.16 * first_flash)
            lift_r = lift_r * fog_lift
            lift_g = lift_g * fog_lift
            lift_b = lift_b * fog_lift
            local m_late = M_K.deblue * smoothstep((fi_float - 898.0) / 5.0)
            local m_tint = M_K.tint * smoothstep((fi_float - 864.0) / 8.0) * (1.0 - smoothstep((fi_float - 884.0) / 4.0)) - 0.5 * smoothstep((fi_float - 885.0) / 4.0) * (1.0 - smoothstep((fi_float - 893.5) / 2.0))
            local highlight = sample_curve({
                {798,1.0},{803,1.083},{814,1.015},{824,1.006},{831,1.005},{845,0.954},{850,0.955},
                {857,0.926},{860,0.926},{861,0.999},{862,0.988},{869,0.97},{870,0.877},{875,0.874},
                {878,0.899},{884,0.905},{888,0.966},{889,1.074},{890,0.944},{891,1.003},{892,1.085},
                {893,1.084},{894,1.004},{896,0.969},{900,0.956},{906,1.0},
            }, fi_float)
            StageScene.SetFilmicGrade(
                lerp(0.92, 0.84, cool_t) * M_K.sat * (1.0 + 0.062 * in_beam) * 0.905,
                lerp(0.94, 0.97, w_glint) * contrast, lerp(lerp(0.28, 0.16, w_glint), 0.10, w892), mid_gamma_1c,
                (lerp(0.96, 0.84, cool_t) + 0.04 * w803_warm) * (1.0 + 0.14 * m_late),
                lerp(0.99, 0.96, cool_t) - 0.02 * w803_warm,
                (lerp(1.01, 1.08, cool_t) - 0.02 * w803_warm) * (1.0 - 0.12 * m_late),
                highlight * (lerp(1.00, 0.90, cool_t) + 0.08 * w803_warm) * (1.0 - 0.050 * m_tint) * (1.0 + 0.10 * m_late),
                highlight * (lerp(1.00, 0.99, cool_t) - 0.02 * w803_warm) * (1.0 + 0.020 * m_tint),
                highlight * (lerp(1.00, 1.06, cool_t) - 0.02 * w803_warm) * (1.0 - 0.010 * m_tint) * (1.0 - 0.10 * m_late) * (1.0 + 0.11 * math.min(m_tint, 0.0)),
                lift_r * 0.77, lift_g * 0.77, lift_b * 0.77
            )
            StageScene.SetHaze(0.014 + 0.014 * fl_norm + 0.008 * head_lift_k, 0.62, 0.28, 6.5, 0.0,
                               lerp(0.84, 0.68, cool_t),
                               lerp(0.92, 0.92, cool_t),
                               lerp(1.02, 1.18, cool_t))
        end
        local ar = amb_gain * lerp(0.55, 0.50, cool_t)
        local ag = amb_gain * lerp(0.88, 0.90, cool_t)
        local ab = amb_gain * lerp(1.22, 1.36, cool_t)
        local w_glint_lut = smoothstep((fi_float - 852.0) / 6.0) * (1.0 - smoothstep((fi_float - 895.0) / 5.0))
        local wall_lm = sample_curve(M_WALL, fi_float) * 2.0 ^ m_tab(M_WALL_FIX, M_K.ft) * (m_end and 1.0 or math.min(1.0, m_fk))
        if wall_lm > 1.0 then
            StageScene.SetLightPos("L_seg1_bulb", 0.45, 1.55, 4.75)
            local m_on = m_end and math.min(1.0, m_fk) or 1.0
            StageScene.SetLightAim("L_seg1_bulb", 0.0, 0.0, 0.0, 0.0, 0.0, m_end and lerp(1.55, 1.75, m_on) or 10.5)
            StageScene.SetLightScales("L_seg1_bulb", m_end and 0.0 or (M_K.ft < 896.0) and 0.12 or 1.0, 1.0)
            StageScene.SetLight("L_seg1_bulb", true, wall_lm * M_K.he(4), (m_end and lerp(0.58, 0.68, m_on) or 0.95) * M_K.he(5), m_end and lerp(0.93, 0.96, m_on) or 0.98, (m_end and lerp(1.30, 1.22, m_on) or 1.00) / M_K.he(5))
        end
        local end_slp_1c = lerp(0.86, 0.93, w_glint_lut)
        StageScene.SetGrade(lerp(1.00, 0.94, cool_t), 1.00, lerp(1.00, 1.04, cool_t), ev_1c - 0.16 * w_glint_lut, 0.96, end_slp_1c, ar, ag, ab, 2.35, true)
    else
        StageScene.SetAtmosphere(0.002, 0.008, 0.010, 0.012, 2.5, 26.0, 0.004, 0.005, 0.006)
        local ev_cal = ev_pin + 0.46
        StageScene.SetLight("L_door2_room",     room_lm > 5.0,  room_lm * 0.36,  1.00, 0.90, 0.74)
        StageScene.SetLight("L_door2_front",    front_lm > 5.0, front_lm * 0.58, 1.00, 0.95, 0.86)
        StageScene.SetLight("L_door2_daylight", false,          0.0,             0.84, 0.90, 0.92)
        StageScene.SetLight("L_door2_p1c_fill", day_lm > 5.0,   day_lm * 0.98,   dr, dg, db)
        StageScene.SetLight("L_seg1_ambient",   true, lerp(1450.0, 720.0, warm_t), 0.84, 0.90, 0.92)
        StageScene.SetLight("L_seg1_bulb",      false, 0.0, 1.0, 0.96, 0.90)
        StageScene.SetGrade(gr, gg, gb, ev_cal, 0.26, 0.94, 0.012, 0.013, 0.014, 1.10, true)
    end
end
local function update_phase1c_live(dt, jt, px, pz)
    local start_fi = 777.0
    local fi_float = clamp(start_fi + jt * 29.97, start_fi, 939.0)
    local fi = math.floor(fi_float + 0.5)
    apply_phase1c_frame(fi_float)
    local subdued = StageScene.ReducedFlashing()
    if subdued or fi_float >= 933.0 then
        local flash = smoothstep((fi_float - 800) / 20) * (1 - smoothstep((fi_float - 920) / 17.5))
        local lamp = 1 - smoothstep((fi_float - 783) / 16)
        M_K.look_1d(939)
        local closing = smoothstep((fi_float - 933) / 5)
        local on = math.max(flash, lamp)
        StageScene.SetLightPos("L_door2_room", 1.52, 1.50, 5.98)
        StageScene.SetLightAim("L_door2_room", 0.79, -0.52, 0.28, 123, 83, 2.4)
        StageScene.SetLight("L_door2_room", on > 0, 426 * on, 1, 0.92, 0.77)
        StageScene.SetLightPos("L_door2_front", 0.72, 1.34, 6.33)
        StageScene.SetLightAim("L_door2_front", 0.92, -0.34, -0.09, 118, 72, 3.6)
        StageScene.SetLight("L_door2_front", on > 0, 252 * on, 0.82, 0.9, 1)
        StageScene.SetDof(true, 2.1, 5.6, 29, false, 0.8)
        StageScene.SetGrade(0.88, 0.96, 1.06, lerp(-1.16, -0.88, closing), 0.56, 0.90, 0.012, 0.015, 0.020, 0.80, true)
    end
    if StageScene.SetCameraTremble and fi_float >= 802.0 and fi_float < 937.0 then
        StageScene.SetCameraTremble(sample_curve(M_K.TREMBLE, fi_float))
    end
    ConceptLoop.p1c_fired = ConceptLoop.p1c_fired or {}
    local trk = load_p1c_track()
    local row = trk and trk[fi]
    local flash_on = row and ((row[2] > 1600.0) or (row[3] > 500.0)) or false
    if flash_on and not ConceptLoop.p1c_flash_prev then
        emit_p1c_hook("on_light_flash", fi, row and math.max(row[2], row[3]) or 0.0)
    end
    ConceptLoop.p1c_flash_prev = flash_on
    if fi >= 802 and not ConceptLoop.p1c_fired.head then
        ConceptLoop.p1c_fired.head = true
        emit_p1c_hook("on_head_appears")
    end
    if fi_float >= 822.0 and not ConceptLoop.p1c_fired.hands then
        ConceptLoop.p1c_fired.hands = true
        emit_p1c_hook("on_hands_grab_head")
    end
    if fi >= 858 and not ConceptLoop.p1c_fired.worms then
        ConceptLoop.p1c_fired.worms = true
        emit_p1c_hook("on_worms_come_out")
    end
    if fi >= 919 and not ConceptLoop.p1c_fired.knob then
        ConceptLoop.p1c_fired.knob = true
        emit_p1c_hook("on_face_at_knob_height")
    end
    if fi_float >= 936.8 and not ConceptLoop.p1c_fired.slam then
        ConceptLoop.p1c_fired.slam = true
        emit_p1c_hook("on_door_slam")
        StageScene.SetCameraShake(0.65, 0.22)
    end
    if fi >= 933 and fi <= 938 and pz > 5.65 and pz < 7.10 and px > 0.46 then
        local dx = math.max(-0.22, 0.44 - px)
        StageScene.NudgePlayer(dx, 0.0)
        if not ConceptLoop.p1c_slam_pushed then
            ConceptLoop.p1c_slam_pushed = true
            Fox.Log("P1C_EVENT:slam_pushback")
        end
    end
end
local function update_ball_cycle(dt, pz)
    local m = ConceptLoop.markers
    local period = 1.48
    local radius, strike_x, strike_z = 0.098, 1.022, 6.225
    if not ConceptLoop.ball_rest then
        if ConceptLoop.child_head_enabled then
            ConceptLoop.ball_rest = {sample_fig1c_ball_pos(777.0)}
        else
            ConceptLoop.ball_rest = {1.54, 0.095, 6.20}
        end
    end
    local rest = ConceptLoop.ball_rest
    local tx, ty, tz = rest[1], rest[2], rest[3]
    local t = ConceptLoop.ball_cycle_t + dt
    if not ConceptLoop.ball_release and t >= period then
        t = t - period
        ConceptLoop.ball_impacts_seen = ConceptLoop.ball_impacts_seen + 1
        local count = ConceptLoop.ball_impacts_seen
        local can_see = StageScene.IsPointInView(strike_x, 0.25, strike_z, 7.6, 0.82)
        ConceptLoop.ball_release = count >= 3 and (pz >= 4.75 or
                                   (ConceptLoop.saw_ball_strike and pz >= 3.7 and can_see))
        if can_see and pz >= 2.55 then ConceptLoop.saw_ball_strike = true end
        local impact = {strike_x, 0.16, strike_z}
        local near = smoothstep((pz - 1.2) / 3.8)
        StageScene.PlayAudio("panel_knock_" .. (1 + ((count - 1) % 3)), impact,
                            ConceptLoop.ball_release and 1.00 or 0.51 + 0.28 * near, false, "")
        Fox.Log(string.format("P1B_EVENT:ball_thud_%d", count))
        if ConceptLoop.ball_release then
            StageScene.PlayAudio("panel_latch", {m.door2[1], 0.97, strike_z}, 0.93, false, "")
            Fox.Log("P1B_EVENT:latch_released")
        end
    end
    ConceptLoop.ball_cycle_t = t
    local bx, by, bz, angle = strike_x, radius, strike_z, 0.0
    if not ConceptLoop.ball_release then
        local drift = 0.118 + 0.045 * smoothstep((pz - 2.7) / 2.0)
        local back = t < 0.36 and (1.0 - (1.0 - t / 0.36) ^ 2)
                     or 1.0 - ((t - 0.36) / (period - 0.36)) ^ 3
        bx = strike_x - drift * back
        bz = strike_z - 0.022 * back
        if ConceptLoop.ball_impacts_seen > 0 then
            local hop = clamp(t / 0.15, 0, 1)
            by = by + 0.048 * hop * (1.0 - hop)
            if t >= 0.15 and t - dt < 0.15 then
                local tap = 1 + (ConceptLoop.ball_impacts_seen - 1) % 3
                StageScene.PlayAudio("floor_tap_" .. tap, {bx, 0.03, bz}, 0.67, false, "world")
            end
        end
    else
        local hit = smoothstep(t / 0.115)
        local u = clamp((t - 0.115) / 1.77, 0.0, 1.0)
        local slide = smoothstep(u)
        bx = lerp(strike_x - 0.041 * hit, tx, slide)
        bz = lerp(strike_z, tz, slide) - 0.055 * math.sin(slide * math.pi)
        by = lerp(radius, ty, slide)
        local ajar = ConceptLoop.child_head_enabled and sample_curve(M_K.DOOR_OPEN, 777.0) or 42.0
        angle = ajar * (1.0 - (1.0 - clamp(t / 1.52, 0.0, 1.0)) ^ 2.35)
        if t >= 0.12 and not ConceptLoop.door2_hinge_fired then
            ConceptLoop.door2_hinge_fired = true
            StageScene.PlayAudio("hinge_ajar", {m.door2[1], 0.81, m.door2[3]}, 1.0, false, "world")
        end
        if bx >= m.door2[1] and not ConceptLoop.ball_entered_fired then
            ConceptLoop.ball_entered_fired = true
            emit_p1c_hook("on_ball_enters_room")
        end
    end
    ConceptLoop.door2_open_deg = angle
    local face = 1 + 1.15 * smoothstep(angle / 24)
    StageScene.SetPropTint("door2", 0.30 * face, 0.46 * face, 0.66 * face, 1.0)
    StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -angle, 0.0, 1.0, 1.0, 1.0)
    local roll = 180.0 / (math.pi * radius)
    local end_angle = ConceptLoop.child_head_enabled and math.deg((tx - 1.20) / 0.095) or 0.0
    StageScene.SetPropTransform("purple_ball", bx, by, bz, (bz - tz) * roll, 0.0, end_angle + (tx - bx) * roll, 1.0, 1.0, 1.0)
    return ConceptLoop.ball_release and t >= 1.885
end
M_K.DAY  = { {0.00, 0.30}, {0.35, 0.30}, {1.28, 0.64}, {1.50, 0.50}, {2.50, 1.07}, {4.10, 0.98}, {5.20, 0.68} }
M_K.VEIL = { {-1.0, 0.20}, {0.35, 0.10}, {1.28, 0.16}, {1.50, 0.03}, {2.50, 0.03}, {4.00, 0.00} }
M_K.BACK = { {-1.0, 300}, {0.35, 150}, {1.28, 1900}, {1.50, 330}, {2.50, 60}, {4.10, 0} }
M_K.IRIS = { {0.35, -0.40}, {1.28, 0.34}, {1.50, 0.18}, {2.50, -0.05}, {4.10, 0.00}, {5.20, 0.00} }
local function update_ambient_and_fog(dt, px, py, pz)
    local m = ConceptLoop.markers
    ConceptLoop.fan_angle = (ConceptLoop.fan_angle + dt * 1150.0) % 360.0
    StageScene.SetPropTransform("exhaust_fan_0", -12.62, 2.48, 0.44, 0.0, 0.0, ConceptLoop.fan_angle,        0.90, 0.90, 1.0)
    StageScene.SetPropTransform("exhaust_fan_1", -13.18, 2.48, 0.44, 0.0, 0.0, ConceptLoop.fan_angle + 37.0, 0.90, 0.90, 1.0)
    StageScene.SetPropTransform("exhaust_fan_2", -13.74, 2.48, 0.44, 0.0, 0.0, ConceptLoop.fan_angle + 73.0, 0.90, 0.90, 1.0)
    local target = FOG_SEG1
    local target_look = LOOK_SEG1
    if px < -14.4 then
        target = FOG_STAIRS
        target_look = LOOK_END_STAIRS
    elseif px < -11.8 and pz < 15.2 then
        target = FOG_SEG3
        target_look = LOOK_END_CORRIDOR
    elseif pz > 14.5 or (px < -1.2 and pz > 13.8) then
        target = FOG_SEG2
        target_look = LOOK_SEG2
    end
    local k = clamp(dt * 2.2, 0.0, 1.0)
    local f = ConceptLoop.fog
    f.dens = lerp(f.dens, target.dens, k)
    f.r    = lerp(f.r,    target.r,    k)
    f.g    = lerp(f.g,    target.g,    k)
    f.b    = lerp(f.b,    target.b,    k)
    f.near = lerp(f.near, target.near, k)
    f.far  = lerp(f.far,  target.far,  k)
    f.lr   = lerp(f.lr,   target.lr,   k)
    f.lg   = lerp(f.lg,   target.lg,   k)
    f.lb   = lerp(f.lb,   target.lb,   k)
    apply_fog(f)
    if ConceptLoop.phase ~= "jumpscare" and ConceptLoop.phase ~= "ambush" and
       ConceptLoop.phase ~= "chase_toys" and ConceptLoop.phase ~= "hsh_grab" then
        ConceptLoop.look = ConceptLoop.look or copy_look(LOOK_SEG1)
        blend_look(ConceptLoop.look, target_look, k)
    end
end
local END_FAN_HUBS = {
    { name = "ExhaustFan_Blades_L", x = -0.54, y = 2.22, z = -22.08 },
    { name = "ExhaustFan_Blades_C", x =  0.00, y = 2.22, z = -22.08 },
    { name = "ExhaustFan_Blades_R", x =  0.54, y = 2.22, z = -22.08 },
}
local function load_end_keyframes()
    if ConceptLoop.end_keyframes then return ConceptLoop.end_keyframes end
    local kf = {
        fps = 29.97003,
        flying = {},
        flying_frames = {},
        wall = {},
        wall_frames = {},
    }
    local raw = StageScene.ReadConceptFile(ConceptLoop.END_SET_KEYFRAMES)
    if raw and #raw > 0 then
        kf.fps = tonumber(raw:match('"fps"%s*:%s*([%-%d%.]+)')) or 29.97003
        local fly_sec = raw:match('"flying_door_2273_2278"%s*:%s*%[(.-)%]%s*,%s*"wall_door_2384_2511"')
        if fly_sec then
            for blk in fly_sec:gmatch("%b{}") do
                local fr = tonumber(blk:match('"frame"%s*:%s*(%d+)'))
                local px, py, pz = blk:match('"position_m"%s*:%s*%[%s*([%-%d%.]+)%s*,%s*([%-%d%.]+)%s*,%s*([%-%d%.]+)%s*%]')
                local rx, ry, rz = blk:match('"rotation_euler_deg"%s*:%s*%[%s*([%-%d%.]+)%s*,%s*([%-%d%.]+)%s*,%s*([%-%d%.]+)%s*%]')
                if fr and px and rx then
                    kf.flying[fr] = {
                        px = tonumber(px), py = tonumber(py), pz = tonumber(pz),
                        rx = tonumber(rx), ry = tonumber(ry), rz = tonumber(rz),
                    }
                    table.insert(kf.flying_frames, fr)
                end
            end
        end
        local wall_sec = raw:match('"wall_door_2384_2511"%s*:%s*%[(.*)%]')
        if wall_sec then
            for blk in wall_sec:gmatch("%b{}") do
                local fr = tonumber(blk:match('"frame"%s*:%s*(%d+)'))
                local ang = tonumber(blk:match('"hinge_angle_deg"%s*:%s*([%-%d%.]+)'))
                if fr and ang then
                    kf.wall[fr] = ang
                    table.insert(kf.wall_frames, fr)
                end
            end
        end
    end
    table.sort(kf.flying_frames)
    table.sort(kf.wall_frames)
    ConceptLoop.end_keyframes = kf
    Fox.Log(string.format("END_EVENT:keyframes_loaded flying=%d wall=%d fps=%.5f",
        #kf.flying_frames, #kf.wall_frames, kf.fps))
    return kf
end
local function sample_flying_door(frame_f)
    local kf = load_end_keyframes()
    local list = kf.flying_frames
    if #list == 0 then
        local u = clamp((frame_f - 2273.0) / 5.0, 0.0, 1.0)
        return lerp(-0.995, 0.998, u), 0.06 * math.sin(u * math.pi), -21.10 - 0.14 * math.sin(u * math.pi),
               0.0, 44.0 * math.sin(u * math.pi), -3.0 * math.sin(u * math.pi)
    end
    if frame_f <= list[1] then
        local a = kf.flying[list[1]]
        return a.px, a.py, a.pz, a.rx, a.ry, a.rz
    end
    if frame_f >= list[#list] then
        local b = kf.flying[list[#list]]
        return b.px, b.py, b.pz, b.rx, b.ry, b.rz
    end
    local f0 = math.floor(frame_f)
    local f1 = math.min(f0 + 1, list[#list])
    local a = kf.flying[f0] or kf.flying[list[1]]
    local b = kf.flying[f1] or a
    local u = clamp(frame_f - f0, 0.0, 1.0)
    return lerp(a.px, b.px, u), lerp(a.py, b.py, u), lerp(a.pz, b.pz, u),
           lerp(a.rx, b.rx, u), lerp(a.ry, b.ry, u), lerp(a.rz, b.rz, u)
end
local function sample_wall_door_angle(frame_f)
    local kf = load_end_keyframes()
    local list = kf.wall_frames
    if #list == 0 then
        local u = clamp((frame_f - 2384.0) / 127.0, 0.0, 1.0)
        return lerp(0.5, 125.0, smoothstep(u))
    end
    if frame_f <= list[1] then return kf.wall[list[1]] end
    if frame_f >= list[#list] then return kf.wall[list[#list]] end
    local f0 = math.floor(frame_f)
    local f1 = math.min(f0 + 1, list[#list])
    local a = kf.wall[f0] or kf.wall[list[1]]
    local b = kf.wall[f1] or a
    return lerp(a, b, clamp(frame_f - f0, 0.0, 1.0))
end
local function set_end_lamp(name, is_on, lumen, r, g, b)
    StageScene.SetPropVisible(name .. "_Housing", true)
    StageScene.SetPropVisible(name .. "_Glass", is_on)
    StageScene.SetPropVisible(name .. "_Glass_Off", not is_on)
    local light_name = "L_end_lamp_" .. name:sub(#"Lamp_Corridor_" + 1)
    StageScene.SetLight(light_name, is_on and (lumen > 0.0), is_on and lumen or 0.0, r, g, b)
end
local function set_end_lamp_hidden(name, hidden)
    StageScene.SetPropVisible(name .. "_Housing", not hidden)
    if hidden then
        StageScene.SetPropVisible(name .. "_Glass", false)
        StageScene.SetPropVisible(name .. "_Glass_Off", false)
    end
end
local function set_end_fans_dimmed(dimmed)
    for _, suf in ipairs({ "L", "C", "R" }) do
        StageScene.SetPropVisible("ExhaustFan_Housing_" .. suf, not dimmed)
        StageScene.SetPropVisible("ExhaustFan_Housing_" .. suf .. "_Dim", dimmed)
        StageScene.SetPropVisible("ExhaustFan_Blades_" .. suf, not dimmed)
    end
end
local function apply_end_smoke_frame(fi, in_stairs)
    if in_stairs then
        StageScene.SetVolSmoke(0.0)
        StageScene.SetPropVisible("end_fan_veil", false)
        StageScene.SetPropVisible("end_smoke_burst", false)
        StageScene.SetPropVisible("end_corner_fog", false)
        StageScene.SetPropVisible("ExhaustFan_HazeCard_Bar", false)
        return
    end
    local f = fi or 2150.0
    local is_sprint = (f < 2190.0)
    local fans_dim = (f >= 2195.0)
    set_end_fans_dimmed(fans_dim)
    local veil_a = is_sprint and 0.42 or 0.0
    local card_a = is_sprint and 1.00 or 0.0
    local drift_v = math.sin(f * 0.04) * 0.03
    StageScene.SetPropVisible("end_fan_veil", veil_a > 0.01)
    StageScene.SetPropTransform("end_fan_veil", drift_v, 2.22, -21.45, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropTint("end_fan_veil", 1.0, 1.0, 1.0, veil_a)
    StageScene.SetPropVisible("ExhaustFan_HazeCard_Bar", card_a > 0.02)
    StageScene.SetPropTint("ExhaustFan_HazeCard_Bar", 1.0, 1.0, 1.0, card_a)
    StageScene.SetPropVisible("end_smoke_burst", false)
    StageScene.SetPropVisible("end_corner_fog", false)
    local burst_p = 0.0
    if f >= 2273.0 and f <= 2294.0 then
        burst_p = smoothstep((f - 2273.0) / 5.0) * (1.0 - smoothstep((f - 2284.0) / 10.0))
    end
    local clear_p = (f >= 2278.0 and f <= 2450.0) and (smoothstep((f - 2278.0) / 10.0) * (1.0 - smoothstep((f - 2292.0) / 158.0))) or 0.0
    local corner_t = smoothstep((f - 2180.0) / 40.0)
    local open_t = smoothstep((f - 2384.0) / 50.0)
    local open_cold = (not in_stairs and f > 2400.0 and f <= 2600.0) and smoothstep((f - 2400.0) / 10.0) or 0.0
    local dust_neut = smoothstep((f - 2262.0) / 10.0) * (1.0 - smoothstep((f - 2402.0) / 12.0))
    local extra_fog = math.max(burst_p, clear_p * 0.25)
    local dens = lerp(0.011, 0.015, extra_fog) * lerp(1.0, 0.55, dust_neut) * lerp(1.0, 0.65, open_t)
    local fr   = lerp(lerp(lerp(0.28, 0.44, extra_fog), 0.54, dust_neut), 0.42, open_cold)
    local fg   = lerp(lerp(lerp(0.50, 0.60, extra_fog), 0.56, dust_neut), 0.54, open_cold)
    local fb   = lerp(lerp(lerp(0.86, 0.84, extra_fog), 0.58, dust_neut), 0.70, open_cold)
    StageScene.SetAtmosphere(dens, fr, fg, fb, 2.80, 18.5,
                             lerp(FOG_END_CORRIDOR.lr, 0.014, open_cold),
                             lerp(FOG_END_CORRIDOR.lg, 0.022, open_cold),
                             lerp(FOG_END_CORRIDOR.lb, 0.032, open_cold))
    StageScene.SetLightPos("L_end_fan_backlight", 0.00, 2.08, -21.55)
    StageScene.SetLightAim("L_end_fan_backlight", 0.20, -0.30, 0.93, 164.0, 96.0, 20.0)
    local fan_lm = lerp(8200.0, lerp(4400.0, 3200.0, open_t), corner_t)
    fan_lm = lerp(fan_lm, 2800.0, dust_neut)
    if open_cold > 0.01 then
        local fan_open = sample_curve({{2400.0, 2800.0}, {2418.0, 3400.0}, {2470.0, 2800.0}, {2511.0, 400.0}, {2560.0, 2300.0}}, f)
        fan_lm = lerp(fan_lm, fan_open, open_cold)
    end
    StageScene.SetLight("L_end_fan_backlight", true, fan_lm,
                        lerp(lerp(0.30, 0.68, dust_neut), 0.64, open_cold),
                        lerp(lerp(0.72, 0.80, dust_neut), 0.84, open_cold),
                        lerp(lerp(1.00, 0.90, dust_neut), 1.04, open_cold))
    local blood_key_lm = lerp(1950.0, lerp(1650.0, 1550.0, open_t), corner_t)
    local k_2276 = smoothstep((f - 2266.0) / 6.0) * (1.0 - smoothstep((f - 2286.0) / 8.0))
    local k_2379 = smoothstep((f - 2325.0) / 40.0) * (1.0 - smoothstep((f - 2392.0) / 10.0))
    if f >= 2262.0 and f <= 2295.0 then
        StageScene.SetLightPos("L_end_blood_key", 0.55, 1.65, -18.90)
        StageScene.SetLightAim("L_end_blood_key", -0.88, -0.18, -0.44, 148.0, 88.0, 8.5)
        StageScene.SetLight("L_end_blood_key", true, 3600.0, 0.90, 0.94, 0.98)
    elseif f > 2295.0 and f <= 2400.0 then
        StageScene.SetLightPos("L_end_blood_key", -0.40, 1.68, -18.75)
        StageScene.SetLightAim("L_end_blood_key", 0.86, -0.24, -0.45, 152.0, 92.0, 9.5)
        StageScene.SetLight("L_end_blood_key", true, lerp(4600.0, 7200.0, k_2379), 0.88, 0.93, 0.96)
    elseif open_cold > 0.01 then
        local bk_open = sample_curve({{2400.0, 3400.0}, {2418.0, 1750.0}, {2470.0, 1380.0}, {2511.0, 2600.0}, {2560.0, 2750.0}}, f)
        local bk_dy   = sample_curve({{2400.0, -0.28},  {2418.0, -0.24},  {2470.0, -0.22},  {2511.0, 0.16},   {2560.0, -0.18}}, f)
        StageScene.SetLightPos("L_end_blood_key", -0.55, 1.65, -19.20)
        StageScene.SetLightAim("L_end_blood_key", 0.84, bk_dy, -0.46, 162.0, 108.0, 11.5)
        StageScene.SetLight("L_end_blood_key", true, bk_open, 0.68, 0.86, 1.06)
    else
        StageScene.SetLightPos("L_end_blood_key", -0.25, 1.95, -18.60)
        StageScene.SetLightAim("L_end_blood_key", 0.72, -0.42, -0.55, 166.0, 98.0, 11.5)
        StageScene.SetLight("L_end_blood_key", true, blood_key_lm,
                            lerp(0.44, 0.84, dust_neut), lerp(0.78, 0.86, dust_neut), lerp(1.00, 0.88, dust_neut))
    end
    local bloom_w = lerp(2.60, 1.45, corner_t) * lerp(1.0, 0.68, math.max(dust_neut, open_cold * 0.72))
    local bloom_e = lerp(1.75, 1.50, corner_t)
    local bloom_s = lerp(3.40, 2.25, corner_t)
    StageScene.SetBloom(bloom_w, bloom_e, bloom_s)
    apply_look(LOOK_END_CORRIDOR, true)
    if open_cold > 0.01 then
        local lf_k = sample_curve({{2400.0, 0.80}, {2418.0, 4.35}, {2470.0, 3.85}, {2511.0, 2.75}, {2560.0, 2.15}}, f)
        StageScene.SetLens(0.95, 0.24, 0.44)
        StageScene.SetFilmicGrade(0.83, 0.94, 0.36, 0.92,
                                  lerp(0.80, 0.88, open_cold), lerp(0.94, 0.97, open_cold), lerp(1.08, 1.07, open_cold),
                                  1.00, 0.99, 0.98,
                                  0.020 * lf_k, 0.029 * lf_k, 0.038 * lf_k)
    end
    StageScene.SetHaze(lerp(0.016, 0.018, corner_t) * lerp(1.0, 0.45, dust_neut) * lerp(1.0, 0.55, open_cold),
                       LOOK_END_CORRIDOR.h_an, LOOK_END_CORRIDOR.h_hf,
                       LOOK_END_CORRIDOR.h_md, LOOK_END_CORRIDOR.h_by,
                       lerp(lerp(0.28, 0.56, dust_neut), 0.48, open_cold),
                       lerp(lerp(0.64, 0.58, dust_neut), 0.62, open_cold),
                       lerp(lerp(1.00, 0.60, dust_neut), 0.78, open_cold))
    local vol_phase = f * 0.08
    if f >= 2272.0 and f <= 2295.0 then
        local b_in = smoothstep((f - 2272.0) / 3.5)
        local b_out = 1.0 - smoothstep((f - 2282.0) / 13.0)
        local b_k = clamp(b_in * b_out, 0.0, 1.0)
        local d_vol = lerp(0.82, 1.15, b_k)
        StageScene.SetVolSmoke(d_vol, -0.30, 1.15, -20.85, 1.15, 1.35, 1.10, 0.20, 0.0,
                               0.70, 0.71, 0.72, 0.048, 0.68, 2.45, vol_phase)
    elseif f > 2295.0 and f <= 2400.0 then
        local linger_u = smoothstep((f - 2295.0) / 235.0)
        local d_vol = lerp(1.32, 0.45, linger_u)
        StageScene.SetVolSmoke(d_vol, -0.25, 0.95, -20.95, 1.45, 1.30, 1.75, 0.45, 0.0,
                               0.68, 0.69, 0.70, 0.044, 0.56, 1.90, vol_phase)
    elseif open_cold > 0.01 then
        local open_u = smoothstep((f - 2410.0) / 140.0)
        local d_vol = lerp(0.10, 0.05, open_u)
        StageScene.SetVolSmoke(d_vol, -0.25, 0.85, -20.85, 1.50, 1.25, 1.70, 0.55, 0.0,
                               0.54, 0.66, 0.78, 0.024, 0.46, 2.20, vol_phase)
    elseif f > 2400.0 and f <= 2580.0 then
        local open_u = smoothstep((f - 2410.0) / 140.0)
        local d_vol = lerp(0.22, 0.12, open_u)
        StageScene.SetVolSmoke(d_vol, -0.20, 0.85, -20.85, 1.45, 1.25, 1.65, 0.55, 0.0,
                               0.76, 0.73, 0.68, 0.024, 0.45, 2.20, vol_phase)
    else
        StageScene.SetVolSmoke(0.0)
    end
    local open_ev_extra = (open_cold > 0.01) and sample_curve({
        {2400.0, 0.00}, {2418.0, 1.08}, {2470.0, 0.96}, {2511.0, 0.54}, {2560.0, 1.18},
    }, f) or ((f > 2400.0) and sample_curve({
        {2400.0, 0.00}, {2418.0, 0.78}, {2470.0, 0.98}, {2511.0, 1.24}, {2560.0, 0.98},
    }, f) or 0.0)
    local amb_open = (open_cold > 0.01) and sample_curve({{2400.0, 1.0}, {2418.0, 2.55}, {2470.0, 2.65}, {2511.0, 1.35}, {2560.0, 1.55}}, f) or 1.0
    local ev_pin = lerp(-3.36, lerp(-3.26, -3.02, open_t), corner_t) + dust_neut * 0.48 - k_2276 * 0.42 + k_2379 * 0.52 + open_ev_extra
    StageScene.SetGrade(lerp(lerp(0.92, 0.99, dust_neut), 0.96, open_cold),
                        lerp(0.99, 0.99, open_cold),
                        lerp(lerp(1.06, 1.00, dust_neut), 1.03, open_cold), ev_pin,
                        lerp(0.80, 0.78, open_cold), lerp(0.88, 0.88, open_cold),
                        lerp(lerp(0.006, 0.011, dust_neut), 0.017 * amb_open, open_cold),
                        lerp(lerp(0.011, 0.012, dust_neut), 0.025 * amb_open, open_cold),
                        lerp(lerp(0.020, 0.013, dust_neut), 0.034 * amb_open, open_cold), 0.78, true)
end
local function apply_end_descent_frame(fi)
    local u = clamp((fi - 2861.0) / 159.0, 0.0, 1.0)
    local us = smoothstep(u)
    StageScene.SetDof(true, lerp(1.25, 0.28, us), lerp(1.35, 0.75, us), lerp(75.0, 180.0, us), false, 0.0)
    local soft_desc = sample_curve({ {2861.0, 0.28}, {2880.0, 0.28}, {2950.0, 0.62}, {3020.0, 0.74} }, fi)
    StageScene.SetLens(lerp(0.85, 1.85, us), lerp(0.28, 0.64, us), soft_desc)
    local bulb_lm = sample_curve({ {2861.0, 2100.0}, {2880.0, 2200.0}, {2950.0, 950.0}, {3020.0, 260.0} }, fi)
    local mid_lm  = sample_curve({ {2861.0, 3800.0}, {2880.0, 4100.0}, {2950.0, 2100.0}, {3020.0, 580.0} }, fi)
    local deep_lm = sample_curve({ {2861.0, 4200.0}, {2880.0, 4500.0}, {2950.0, 2600.0}, {3020.0, 820.0} }, fi)
    StageScene.SetLight("L_end_stair_bulb", true, bulb_lm, 0.96, lerp(0.92, 0.74, us), lerp(0.86, 0.68, us))
    StageScene.SetLightPos("L_end_stair_glow", 2.60, 0.15, -20.70)
    StageScene.SetLight("L_end_stair_glow", true, mid_lm * 0.45, 0.96, lerp(0.90, 0.72, us), lerp(0.84, 0.66, us))
    StageScene.SetLight("L_end_stair_mid",  true, mid_lm,  0.96, lerp(0.90, 0.76, us), lerp(0.84, 0.72, us))
    StageScene.SetLight("L_end_stair_deep", true, deep_lm, 0.98, lerp(0.88, 0.68, us), lerp(0.80, 0.64, us))
    local fr = lerp(0.54, 0.24, us)
    local fg = lerp(0.50, 0.21, us)
    local fb = lerp(0.44, 0.20, us)
    StageScene.SetAtmosphere(lerp(0.085, 0.280, us), fr, fg, fb, lerp(0.60, 0.18, us), lerp(6.8, 3.6, us),
                             lerp(0.022, 0.008, us), lerp(0.020, 0.007, us), lerp(0.018, 0.007, us))
    StageScene.SetHaze(lerp(0.055, 0.140, us), 0.45, 0.06, 8.5, -3.0,
                       lerp(0.88, 0.72, us), lerp(0.82, 0.64, us), lerp(0.74, 0.62, us))
    local sm_amb = sample_curve({ {2861.0, 0.032}, {2880.0, 0.034}, {2950.0, 0.042}, {3020.0, 0.028} }, fi)
    StageScene.SetVolSmoke(lerp(0.32, 0.88, us), 5.6, -1.8, -20.7, 3.8, 2.8, 2.4, 0.0, -4.5,
                           lerp(0.58, 0.44, us), lerp(0.54, 0.39, us), lerp(0.49, 0.39, us),
                           sm_amb, 0.95, 0.75, fi * 0.025)
    local lift_g = sample_curve({ {2861.0, 0.026}, {2880.0, 0.026}, {2950.0, 0.028}, {3020.0, 0.018} }, fi)
    StageScene.SetFilmicGrade(lerp(0.66, 0.42, us), lerp(0.88, 0.92, us), 0.36, 0.92,
                              lerp(0.96, 1.02, us), lerp(0.96, 0.96, us), lerp(0.92, 0.96, us),
                              lerp(1.02, 1.06, us), lerp(0.98, 0.94, us), lerp(0.92, 0.92, us),
                              lift_g * 1.04, lift_g * 0.98, lift_g * 0.94)
    StageScene.SetBloom(lerp(1.20, 0.80, us), 1.25, 2.15)
    local ev_d = sample_curve({ {2861.0, -4.42}, {2880.0, -4.42}, {2950.0, -4.10}, {3020.0, -4.42} }, fi)
    local amb_d = sample_curve({ {2861.0, 0.034}, {2880.0, 0.034}, {2950.0, 0.034}, {3020.0, 0.018} }, fi)
    StageScene.SetGrade(lerp(0.98, 1.02, us), lerp(0.97, 0.95, us), lerp(0.95, 0.94, us),
                        ev_d, 0.78, 0.86,
                        amb_d * 1.04, amb_d * 0.98, amb_d * 0.94,
                        0.85, true)
end
M_K.LEAVES = {
    {"Corridor_Door_WestOpen1", -0.980, -8.00, 63.0}, {"Corridor_Door_WestOpen2", -0.980, -12.20, 68.0}, {"Corridor_Door_WestMid", -1.000, -16.60, 65.0},
}
M_K.SLAM_AT = 2.62
M_K.SLAM_TIME = 0.17
M_K.LEAF_BREATH = {0.0, 0.08, 0.12}
function M_K.reset_leaves()
    ConceptLoop.end_leaves = { {}, {}, {} }
    for _, leaf in ipairs(M_K.LEAVES) do
        StageScene.SetPropVisible(leaf[1], true)
        StageScene.SetPropTransform(leaf[1], leaf[2], 0.0, leaf[3], 0.0, leaf[4], 0.0, 1.0, 1.0, 1.0)
    end
end
function M_K.slam_leaves(dt, pz)
    for k, leaf in ipairs(M_K.LEAVES) do
        local s = ConceptLoop.end_leaves[k]
        if not s.t and pz <= leaf[3] + M_K.SLAM_AT then
            s.t = 0.0
            StageScene.PlayAudio("door_rush", {-0.7, 1.1, leaf[3] + 0.4}, 0.42, false, "world")
        end
        if s.t and s.t < 2.6 then
            local before = s.t
            s.t = s.t + dt
            local u = clamp(s.t / M_K.SLAM_TIME, 0.0, 1.0)
            local shiver = u >= 1.0 and 1.3 * math.exp(-13 * (s.t - M_K.SLAM_TIME)) * math.sin(62 * (s.t - M_K.SLAM_TIME)) or 0.0
            StageScene.SetPropTransform(leaf[1], leaf[2], 0.0, leaf[3], 0.0, leaf[4] * (1 - u * u) + math.abs(shiver), 0.0, 1.0, 1.0, 1.0)
            if before < M_K.SLAM_TIME and s.t >= M_K.SLAM_TIME then
                StageScene.PlayAudio("door_slam", {-0.96, 1.0, leaf[3] + 0.4}, 0.86 + 0.05 * k, false, "world")
                StageScene.SetCameraShake(0.20, 0.16)
                Fox.Log(string.format("END_EVENT:leaf_slam_%d z=%.3f", k, pz))
            end
        end
        local wait = smoothstep((leaf[3] + 8.5 - pz) / 2.5)
        local age = s.t and math.max(0.0, s.t - 0.06) or 0.0
        local g = M_K.LEAF_BREATH[k] * wait * (0.65 + 0.75 * smoothstep(age / 0.12)) * (1.0 - smoothstep((age - 0.10) / 0.80))
        if g > 0.0 and (k == 1 or (ConceptLoop.end_leaves[k - 1].t or 0.0) > 0.35) then
            local roll = ConceptLoop.time * 0.9 + 2.0 * k
            local out = smoothstep(age / 0.7)
            for j = 0, 3 do
                local a = roll + 1.6 * j
                StageScene.SetPuff(13 + j, -0.30 + 0.62 * out * (0.4 + 0.3 * j) + 0.10 * math.sin(a), 0.42 + 0.42 * j + 0.08 * math.cos(1.2 * a),
                                   leaf[3] + 0.62 + 0.20 * math.cos(0.8 * a) + 0.55 * out, 0.34 + 0.22 * out,
                                   0.050 * g, 0.064 * g, 0.074 * g, 0.97)
            end
        end
    end
end
function M_K.pass_leaves(px, pz)
    for k, leaf in ipairs(M_K.LEAVES) do
        local a = math.rad(leaf[4])
        local tip_x, tip_z = leaf[2] + 0.80 * math.sin(a), leaf[3] + 0.80 * math.cos(a)
        local along = math.abs(pz - tip_z)
        if along < 0.62 and not ConceptLoop.end_leaves[k].t then
            local clear = tip_x + 0.30 * math.cos(along / 0.62 * math.pi / 2)
            if px < clear then StageScene.NudgePlayer(clear - px, 0.0) end
        end
    end
end
local function reset_end_set_visuals()
    set_end_lamp("Lamp_Corridor_S1", true, 2600.0, 0.80, 0.95, 0.90)
    set_end_lamp("Lamp_Corridor_S2", true, 2700.0, 0.82, 0.96, 0.91)
    set_end_lamp("Lamp_Corridor_M1", true, 2800.0, 0.82, 0.96, 0.91)
    set_end_lamp("Lamp_Corridor_N1", true, 1200.0, 0.72, 0.86, 0.98)
    StageScene.SetLight("L_end_south_fill",    true,  2400.0, 0.76, 0.90, 0.88)
    StageScene.SetLight("L_end_fan_backlight", true, 14800.0, 0.42, 0.80, 1.00)
    StageScene.SetLight("L_end_blood_key",     true,  3600.0, 0.46, 0.82, 1.00)
    StageScene.SetLight("L_end_stair_bulb",   false,     0.0, 0.90, 0.95, 1.00)
    StageScene.SetLight("L_end_stair_glow",   false,     0.0, 0.90, 0.95, 1.00)
    StageScene.SetLight("L_end_stair_mid",    false,     0.0, 0.90, 0.95, 1.00)
    StageScene.SetLight("L_end_stair_deep",   false,     0.0, 0.90, 0.95, 1.00)
    StageScene.SetLight("L_end_stair_wash",   false,     0.0, 0.90, 0.95, 1.00)
    StageScene.SetLight("L_end_strip",        false,     0.0, 0.34, 0.60, 1.00)
    ConceptLoop.dust_k = 0
    StageScene.SetPropVisible("FlyingDoor", true)
    StageScene.SetPropTransform("FlyingDoor", -0.995, 0.0, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetPropVisible("WallDoor", false)
    StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    M_K.reset_leaves()
    ConceptLoop.end_lights = {}
    ConceptLoop.end_gap_ready = false
    ConceptLoop.gap_frame = nil
    ConceptLoop.basement_door = "closed"
    ConceptLoop.basement_t = 0.0
    StageScene.SetPropVisible("LandingWallInset", not ConceptLoop.forced_hold)
    StageScene.SetPropVisible("Doorway_Broken", false)
    StageScene.SetPropVisible("BasementDoor", true)
    StageScene.SetPropTransform("BasementDoor", 6.65, -2.56, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    StageScene.SetCollisionOwnerActive("COL_Stairwell_Exit", true)
    StageScene.SetLight("L_basement_exit", false, 0.0, 1.0, 0.79, 0.55)
    StageScene.SetLightPos("L_end_door_throw", 0.0, 1.64, -19.35)
    StageScene.SetLight("L_end_door_throw", false, 0.0, 0.7, 0.85, 1.0)
    StageScene.SetLight("L_end_chaser", false, 0.0, 0.78, 0.86, 1.0)
    for _, name in ipairs({"spill", "floor", "green", "pink", "blue"}) do StageScene.SetLight("L_end_mouth_" .. name, false, 0, 1, 1, 1) end
    StageScene.SetCollisionOwnerActive("COL_FlyingDoor", true)
    StageScene.SetCollisionOwnerActive("COL_WallDoor", true)
    local angles = ConceptLoop.end_fan_angles or { 22.0, 58.0, 12.0 }
    for i, hub in ipairs(END_FAN_HUBS) do
        StageScene.SetPropVisible(hub.name, true)
        StageScene.SetPropTransform(hub.name, hub.x, hub.y, hub.z, 0.0, 0.0, angles[i], 1.0, 1.0, 1.0)
    end
    ConceptLoop.fog = copy_fog(FOG_END_CORRIDOR)
    apply_fog(ConceptLoop.fog)
    apply_end_smoke_frame(2150.0, false)
    StageScene.SetLook("concept", 1.0)
    StageScene.SetBloom(1.85, 1.10, 2.55)
    ConceptLoop.look = copy_look(LOOK_END_CORRIDOR)
    apply_look(ConceptLoop.look, false)
    StageScene.SetGrade(0.95, 1.00, 1.04, -3.46, 0.78, 0.88, 0.036, 0.048, 0.062, 0.82, true)
end
function M_K.begin_grab(at_end)
    local phase = (ConceptLoop.hsh_chase_dist / 1.56) % 1 * 60
    local take = math.ceil(phase / 5)
    ConceptLoop.hsh_grab_active = true
    ConceptLoop.hsh_grab_fi = 1
    ConceptLoop.hsh_grab_pos = {
        x = at_end and 0 or ConceptLoop.hsh_chase_x,
        z = at_end and ConceptLoop.hsh_chase_z or 16.5357,
        phase = phase, remaining = take * 5 - phase, first = 1 + (take % 12) * 31
    }
    Fox.Log("HSH_EVENT:grab_started take=" .. (take % 12))
end
function M_K.advance_grab(dt, at_end, px, pz)
    local g = ConceptLoop.hsh_grab_pos
    ConceptLoop.hsh_grab_fi = ConceptLoop.hsh_grab_fi + dt * HSH_FPS
    local t = ConceptLoop.hsh_grab_fi - 1
    local step = math.min(g.remaining, t * 2.5)
    local distance = step * 1.56 / 60
    local x = g.x + (at_end and 0 or distance)
    local z = g.z - (at_end and distance or 0)
    local delay = g.remaining / 2.5
    local f = math.min(27, (t - delay) * 27 / (27 - delay))
    local yaw = at_end and 180 or 90
    if f < 0 then
        show_hsh_action("hsh_bound", x, 0, z, yaw, 1 + g.phase + step, at_end)
        StageScene.SetPropTint("hsh_bound", 1.42, 1.38, 1.28, 1)
    else
        local settle = smoothstep(f / 6)
        x = lerp(x, at_end and px or px - HSH_GRAB_REACH_M, settle)
        z = lerp(z, at_end and pz + HSH_GRAB_REACH_M or pz, settle)
        show_hsh_action("hsh_grab", x, 0, z, yaw, g.first + f, at_end)
        local gain = (1 + (at_end and 0.65 or 0.15) * smoothstep(f / 12))
                     * (1 - 0.96 * smoothstep((f - 17) / 7))
        StageScene.SetPropTint("hsh_grab", 1.42 * gain, 1.38 * gain, 1.28 * gain, 1)
    end
    if t >= 27 then
        ConceptLoop.hsh_grab_active = false
        ConceptLoop.grab_hold = 0.10
        ConceptLoop.grab_hold_frame = g.first + 27
        Fox.Log("HSH_EVENT:grab_caught")
        on_chase_caught()
    end
end
function M_K.chase_pose(at_end, pos, travel, previous)
    local stride = 1.56
    local ready = ConceptLoop.bound_loaded
    local len = ready and stride or HSH_STRIDE_M
    local phase = (travel / len) % 1.0
    local x, z = at_end and 0.0 or pos, at_end and pos or 16.5357
    if ready then
        local fi = 1.0 + 60.0 * phase
        show_hsh_action("hsh_bound", x, 0.0, z, at_end and 180.0 or 90.0, fi, at_end)
        StageScene.SetPropTint("hsh_bound", 1.42, 1.38, 1.28, 1.0)
    elseif at_end then
        show_hsh_end_chase(pos, 1.0 + HSH_LOOP_FRAMES * phase)
    else
        show_hsh_action("hsh_crawl_loop", pos, 0.0, z, 90.0, 1.0 + HSH_LOOP_FRAMES * phase, false)
    end
    if not at_end then
        StageScene.SetLightPos("L_ambush_flash", pos + 1.99, 1.52, z - 0.38)
        StageScene.SetLightAim("L_ambush_flash", -0.87, -0.44, 0.26, 69.0, 25.0, 3.6)
        StageScene.SetLight("L_ambush_flash", true, 368.0, 1.00, 0.89, 0.78)
        StageScene.SetLightPos("L_kneeling_rim", pos - 0.25, 2.58, z + 0.50)
        StageScene.SetLightAim("L_kneeling_rim", 0.28, -0.93, -0.22, 98.0, 44.0, 3.0)
        StageScene.SetLight("L_kneeling_rim", true, 545.0, 0.62, 0.78, 0.88)
    end
    if previous then
        local beat = math.floor(2.0 * travel / len)
        if beat > math.floor(2.0 * previous / len) then
            local palm = beat % 2 == 0
            local fwd = palm and 1.24 or -0.22
            local lat = palm and 0.10 or -0.36
            local p = at_end and {-lat, 0.08, z - fwd} or {x + fwd, 0.08, z - lat}
            local px, _, pz = StageScene.GetPlayerPos()
            local dist = math.sqrt((p[1] - px)^2 + (p[3] - pz)^2)
            local near = 1.0 - smoothstep((dist - 0.85) / 4.4)
            local seq = {1, 5, 2, 4, 3, 6, 2, 5, 1, 6, 3, 4}
            local take = seq[beat % #seq + 1]
            StageScene.PlayAudio("bound_" .. take, p, (palm and 1.0 or 0.70) * (0.58 + 0.29 * near), false, "world")
            if palm then StageScene.SetCameraShake(0.055 + 0.115 * near, 0.12) end
        end
    end
end
function M_K.level(handle, amount)
    if handle and handle ~= 0 then StageScene.SetAmbienceGain(handle, clamp(amount, 0, 1)) end
end
function M_K.room_sound(dt)
    local c = ConceptLoop
    local a, m = c.audio_handles, c.room_mix
    local x, _, z = StageScene.GetPlayerPos()
    local k = 1 - math.exp(-dt * 2.9)
    if c.end_set_active then
        local at_door = c.end_door_state == "opening" or c.end_door_state == "open"
        local shut = c.end_door_state ~= "wait" and c.end_door_state ~= "flying"
        if at_door and not a.stairs_amb then
            a.stairs_amb = StageScene.PlayAudio("understairs", nil, 0.05, true, "")
        end
        local down = at_door and smoothstep((x - 0.21) / 2.26) or 0
        m.descent = lerp(m.descent, down, k)
        local approach = smoothstep((-z - 1.9) / 14.4)
        local fade = c.end_fade_started and 1 - smoothstep(c.end_fade_t / 1.1) or 1
        M_K.level(a.end_fans, (0.41 + 0.28 * approach) * (1 - 0.94 * m.descent) * fade)
        M_K.level(a.fan_rattle, (shut and 0.12 or 0.13 + 0.67 * approach) * (1 - m.descent) * fade)
        M_K.level(a.stairs_amb, (0.18 + 0.82 * m.descent) * fade)
        if at_door and not m.well and x > 1.55 then
            m.well = true
            StageScene.PlayAudio("well_echo", {4.66, -0.95, -20.42}, 0.88, false, "world")
            Fox.Log("ROOM_EVENT:well_echo")
        end
        if at_door and not m.landing and x > 3.76 then
            m.landing = true
            StageScene.PlayAudio("landing_drag", {5.64, -2.48, -20.88}, 0.86, false, "world")
            Fox.Log("ROOM_EVENT:landing_drag")
        end
        return
    end
    local release = c.shot1g_started and smoothstep((c.collapse_t or 0) / 1.85) or 0
    local approach = smoothstep((z - 10.65) / 4.68)
    m.distance = lerp(m.distance, approach, k)
    local corner = m.distance
    if not c.p1c_played and c.reveal_time and c.time - c.reveal_time >= 4.82 and not m.yard_call then
        m.yard_call = true
        StageScene.PlayAudio("yard_call", {-1.01, 1.87, 2.40}, 0.53, false, "world")
        Fox.Log("ROOM_EVENT:yard_call")
    end
    if a.yard then
        local gain = 0.06 + 0.72 * smoothstep((c.time - 0.4) / 3.5)
        if c.p1c_played then
            StageScene.StopAudio(a.yard, 1.45)
            a.yard = nil
        else
            M_K.level(a.yard, gain)
        end
    end
    M_K.level(a.amb, (a.chorus and 0.53 or 0.75) - release * 0.21)
    if a.chorus then
        m.slam = m.slam or c.time
        local swell = smoothstep((c.time - m.slam) / 2.75)
        M_K.level(a.chorus, (0.31 + 0.63 * swell) * (1 - 0.88 * corner) * (1 - release))
    end
    local swarm = (1 - 0.93 * corner) * (1 - release)
    M_K.level(a.worms, (0.55 + 0.15 * smoothstep((z - 7.7) / 2.4)) * swarm)
    m.nest = lerp(m.nest or 0, smoothstep((z - 11.2) / 2.9), k)
    local claws = (1 - 0.96 * m.nest) * (1 - release)
    M_K.level(a.left, (0.53 + 0.29 * smoothstep((z - 6.2) / 1.15)) * claws)
    M_K.level(a.right, (0.29 + 0.59 * smoothstep((z - 6.7) / 2.9)) * claws)
    if not a.toys and (c.phase == "corridor" or c.phase == "toys") and z > 10.7 then
        a.toys = StageScene.PlayAudio("toy_springs", nil, 0.08, true, "")
        a.motor = StageScene.PlayAudio("toy_whirr", nil, 0.03, true, "")
        Fox.Log("ROOM_EVENT:windup")
    end
    M_K.level(a.toys, (0.08 + 0.76 * corner) * (1 - 0.92 * release))
    m.quiet = lerp(m.quiet or 0, smoothstep((z - 15.1) / 1.3), k)
    M_K.level(a.motor, (0.03 + 0.69 * corner) * (1 - 0.62 * m.quiet) * (1 - 0.95 * release))
end
function M_K.chase_mix(dt)
    M_K.room_sound(dt)
    local reaching = ConceptLoop.phase == "ambush" and ConceptLoop.hsh_ambush_stage == "hand_reach"
                     and ConceptLoop.hsh_ambush_fi >= 1932.0 and not ConceptLoop.end_set_active
    local running = (reaching or ConceptLoop.hsh_chase_active) and not ConceptLoop.end_lisa_caught
    StageScene.SetChaseRunning(running)
    local a = ConceptLoop.audio_handles
    local r = ConceptLoop.exertion
    if not running then
        if a.rise then
            StageScene.StopAudio(a.rise, 0.19)
            a.rise = nil
        end
        if a.pursuit then
            StageScene.StopAudio(a.pursuit, 0.52)
            a.pursuit = nil
        end
        if r and r.load > 0.55 and r.next < 0.18 and not ConceptLoop.hsh_grab_active and not ConceptLoop.end_lisa_caught then
            StageScene.PlayAudio("effort_5", nil, 0.52, false, "")
        end
        ConceptLoop.exertion = nil
        return
    end
    local x, _, z = StageScene.GetPlayerPos()
    if not r then
        r = {x=x, z=z, load=0.0, next=0.26, index=0}
        ConceptLoop.exertion = r
    end
    if not a.pursuit then
        a.pursuit = StageScene.PlayAudio("chase_air", nil, 0.91, true, "")
        if a.amb then
            StageScene.StopAudio(a.amb, 1.12)
            a.amb = nil
        end
    end
    local travel = math.sqrt((x-r.x)^2 + (z-r.z)^2)
    r.x, r.z = x, z
    local pace = travel < 0.45 and clamp(travel / math.max(0.001, dt * HSH_PLAYER_RUN_MPS), 0, 1) or 0.0
    r.load = lerp(r.load, pace, math.min(1.0, dt * (pace > r.load and 3.2 or 1.2)))
    r.next = r.next - dt
    if r.next <= 0.0 and r.load > 0.16 then
        local order = {1, 3, 2, 4, 1, 2, 3, 4}
        local take = order[r.index % #order + 1]
        r.index = r.index + 1
        r.next = 1.40 - 0.32 * r.load + 0.135 * math.sin(r.index * 1.84)
        StageScene.PlayAudio("effort_" .. take, nil, 0.20 + 0.45 * r.load, false, "")
    end
end
function M_K.show_reach(fi)
    local anchor = ConceptLoop.hsh_reach_anchor_x
    local strike = ConceptLoop.dive_loaded
    local x0, z0 = anchor - 3.18, 16.5357
    local down = smoothstep((fi - 1944.0) / 19.0)
    local rg = hsh_reach_gain(fi)
    apply_toy_shot_lighting({ S05_1H = true, S05_1H_CEILING = true })
    StageScene.SetLight("Light_Corridor_FarGloom", false, 0, 1, 1, 1)
    if strike then
        show_hsh_action("hsh_dive", x0, 0.0, z0, 90.0, fi, false)
        StageScene.SetPropTint("hsh_dive", 1.36, 1.02, 0.68, 1.0)
    else
        show_hsh_action("hsh_hand_reach", anchor, 0.0, z0, 90.0, math.min(1947.0,fi), false)
        StageScene.SetPropTransform("hsh_hand_reach", anchor - 0.32, 0.0, z0, 0.0, 90.0, 0.0, 0.84, 0.70, 0.84)
    end
    apply_look(LOOK_HSH_REACH, false)
    StageScene.SetPropVisible("toy_set_haze_purple", false)
    apply_fog(FOG_SEG2)
    StageScene.SetBloom(1.15, 0.88, 1.62)
    StageScene.SetLight("Light_Corridor_1G_LeftWallFill", false, 0.0, 0.54, 0.68, 0.94)
    local lift = math.sin(math.pi * smoothstep((fi - 1922.0) / 22.0))
    local ceiling = smoothstep((fi - 1921.0) / 12.0) * (1.0 - smoothstep((fi - 1939.0) / 6.0))
    local fall = smoothstep((fi - 1949.0) / 10.0)
    StageScene.SetLightPos("Light_1H_CeilingAmbient", anchor - 1.14, 2.26, z0 - 0.02)
    StageScene.SetLightAim("Light_1H_CeilingAmbient", -0.26, 0.96, 0.04, 134.0, 81.0, 2.24)
    StageScene.SetLight("Light_1H_CeilingAmbient", true, 2.0 + 1120.0 * ceiling * smoothstep((fi - 1928.0) / 4.0), 0.67, 0.84, 0.88)
    StageScene.SetLightPos("Light_1H_DoorwayFlash", anchor - 1.86, 1.86, z0 - 0.24)
    StageScene.SetLightAim("Light_1H_DoorwayFlash", 0.07, 0.32, -1.00, 168.0, 20.0, 1.91)
    StageScene.SetLight("Light_1H_DoorwayFlash", true, 4.0 + 62.0 * ceiling + 40.0 * fall, 0.80, 0.94, 1.00)
    StageScene.SetLightPos("L_ambush_flash", anchor + 0.10, 0.72 + 0.03 * lift, z0 + 0.20)
    StageScene.SetLightAim("L_ambush_flash", 0.0, 0.0, 0.0, 0.0, 0.0, 1.95)
    StageScene.SetLightScales("L_ambush_flash", 3.4, 0.74)
    StageScene.SetLight("L_ambush_flash", true, 8.0 + (1500.0 + 1700.0 * lift) * rg * (1.0 - 0.78 * down) * (1.0 - 0.86 * smoothstep((fi - 1936.5) / 6.0)) + 26.0 * down,
                        1.00, 0.82, 0.54)
    local catch = smoothstep((fi - 1927.0) / 7.0) * (1.0 - smoothstep((fi - 1938.0) / 5.5))
    local rake = smoothstep((fi - 1933.0) / 8.0)
    StageScene.SetLightPos("Light_1G_WarmFlash_Spot", anchor - 0.11, 1.52, z0 + 0.01)
    StageScene.SetLightAim("Light_1G_WarmFlash_Spot", -0.98, -0.042 - 0.30 * rake, -0.218 + 0.137 * rake, 34.0, 16.0, 1.48)
    StageScene.SetLight("Light_1G_WarmFlash_Spot", catch > 0.001, 14.0 * catch, 1.0, 0.91, 0.72)
    local reveal = smoothstep((fi - 1919) / 8)
    local shadow = lerp(0.017, 0.041 + 0.056 * ceiling + 0.045 * fall, reveal)
    StageScene.SetFilmicGrade(0.83, 0.96, 0.37, 0.94, 0.86, 0.98, 1.04, 1.02, 1.0, 0.94,
                              0.81 * shadow, shadow, 1.12 * shadow)
    StageScene.SetVolSmoke(fall * 1.75, -0.30, 0.44, 16.55, 4.5, 1.28, 2.18, 1.12, 0,
                           0.54, 0.57, 0.63, 0.022, 0.55, 1.66, ConceptLoop.time * 0.53)
    Clockwork.air = 0.42
    local blink = smoothstep((fi - 1938.0) / 7.0) * (1.0 - 0.75 * smoothstep((fi - 1950.0) / 11.0))
    StageScene.SetGrade(0.98, 0.98, 1.02, lerp(-0.22, 0.16, reveal) - 0.14 * ceiling - 0.95 * blink, 0.56, 0.90, 0.008, 0.009, 0.013, 0.85, true)
end
local function enter_end_set(warp_player, start_chase, passage)
    load_end_keyframes()
    if not ConceptLoop.end_set_active then
        if ConceptLoop.audio_handles then
            for k, h in pairs(ConceptLoop.audio_handles) do
                if k ~= "lunge" and k ~= "pursuit" and h and h ~= 0 then
                    StageScene.StopAudio(h, 0.78)
                    ConceptLoop.audio_handles[k] = nil
                end
            end
        end
        if not StageScene.LoadEndSet(ConceptLoop.END_SET_GLB) then
            Fox.Log("END_EVENT:load_failed")
            return false
        end
        ConceptLoop.end_set_active = true
        ConceptLoop.hsh_main_loaded = false
        ConceptLoop.hsh_end_loaded = false
        ConceptLoop.shot1g_loaded = false
        ConceptLoop.fig1c_loaded = false
        ConceptLoop.audio_handles.end_fans = StageScene.PlayAudio("fan_motor", {0.0, 2.22, -21.80}, 0.54, true, "world")
        ConceptLoop.audio_handles.fan_rattle = StageScene.PlayAudio("fan_rattle", nil, 0.12, true, "")
    end
    ConceptLoop.end_lamp_off = false
    ConceptLoop.end_door_state = "wait"
    ConceptLoop.end_door_t = 0.0
    ConceptLoop.end_smoke_fi = 2150.0
    ConceptLoop.end_fade_started = false
    ConceptLoop.end_fade_t = 0.0
    ConceptLoop.door3_rattle_cd = 0.0
    ConceptLoop.end_chase_flag_fired = false
    ConceptLoop.end_lisa_caught = false
    ConceptLoop.end_in_stairs_prev = false
    ConceptLoop.end_fan_angles = { 22.0, 58.0, 12.0 }
    ConceptLoop.end_pos_log_acc = 0.0
    ConceptLoop.phase = "end_corridor"
    ConceptLoop.phase_t = 0.0
    ConceptLoop.hsh_grab_active = false
    ConceptLoop.hsh_grab_fi = 1.0
    ConceptLoop.back_pool = 0.0
    ConceptLoop.sill_adaptation = 0.0
    ConceptLoop.end_started_with_chase = (start_chase == true)
    ConceptLoop.end_run = { speed = 2.22, moving = 1, last_z = -1.60, crossing = passage ~= nil }
    ConceptLoop.hsh_chase_active = (start_chase == true)
    ConceptLoop.hsh_chase_z = 2.60
    ConceptLoop.hsh_chase_dist = 0.0
    StageScene.SetTitleOverlay("", "", 0.0, 0.0)
    reset_end_set_visuals()
    if ConceptLoop.hsh_chase_active then
        ensure_hsh_loaded(true)
        M_K.chase_pose(true, ConceptLoop.hsh_chase_z, 0.0)
        Fox.Log("HSH_EVENT:end_chase_started")
    else
        hide_all_hsh()
    end
    if warp_player then
        local x, yaw, pitch = 0, 0, -1.5
        if passage then x, yaw, pitch = passage.x, passage.yaw, passage.pitch end
        StageScene.WarpPlayer(x, 0, -1.60, yaw, pitch)
        M_K.chase_lighting(-1.60)
        StageScene.SetCameraShake(0.30, 0.34)
    end
    Fox.Log("END_EVENT:entered_end_set")
    return true
end
function M_K.stair_lamp(clear, pass, strength)
    strength = strength or 1
    local pool = lerp(2380.0, 930.0, clear)
    StageScene.SetLightPos("L_end_stair_bulb", 1.62, 1.89, -20.70)
    StageScene.SetLightAim("L_end_stair_bulb", 0.0, 0.0, 0.0, 0.0, 0.0, lerp(1.38, 5.20, pass))
    StageScene.SetLight("L_end_stair_bulb", true, strength * lerp(pool, 1120.0, pass),
                        1.0, lerp(0.78, 0.85, pass), lerp(0.56, 0.71, pass))
    StageScene.SetLightPos("L_end_stair_glow", 1.63, 0.76, -20.70 + 0.114 * pass)
    StageScene.SetLight("L_end_stair_glow", true, strength * lerp(lerp(620.0, 460.0, clear), 290.0, pass),
                        1.0, lerp(0.77, 0.85, pass), lerp(0.56, 0.70, pass))
end
M_K.BILLOWS = {
    {2.70, -0.75, -21.06, 0.72, 0.30}, {3.30, -1.15, -20.36, 0.80, 0.42}, {4.20, -1.45, -21.10, 0.90, 0.46},
    {4.75, -1.25, -20.10, 0.92, 0.80}, {5.75, -1.60, -21.34, 0.80, 0.44}, {5.75, -1.70, -20.02, 0.80, 0.44},
}
function M_K.basement(dt, px, py, pz)
    local descent = smoothstep((px - 1.30) / 3.36)
    local landing = smoothstep((px - 4.84) / 0.86)
    local state = ConceptLoop.basement_door
    local t = ConceptLoop.basement_t
    if not ConceptLoop.end_fade_started then
        local entry = smoothstep((px - 0.24) / 1.54)
        local down = smoothstep((px - 5.00) / 0.63)
        local pass = smoothstep((px - 0.28) / 1.06)
        local fi = ConceptLoop.end_smoke_fi
        local through = ConceptLoop.gap_frame and smoothstep((fi - ConceptLoop.gap_frame) / 12) or 1
        local clear = smoothstep((fi - 2427.0) / 84.0)
        local settled = ConceptLoop.end_door_state == "open"
        local linger = settled and (1.0 - smoothstep((ConceptLoop.end_door_t - 0.95) / 2.35)) or 1.0
        local _, up = StageScene.GetPlayerLook()
        local floor = smoothstep((-up - 0.05) / 0.44)
        local adapt_k = 1.0 - math.exp(-dt * 9.0)
        local low = lerp(ConceptLoop.sill_adaptation, floor, adapt_k)
        ConceptLoop.sill_adaptation = low
        local afterdust = clear * linger * (1.0 - pass) * (0.14 + 0.86 * low)
        M_K.stair_lamp(clear * through, pass)
        StageScene.SetLightPos("L_end_stair_mid", 2.73, 0.34, -20.735)
        StageScene.SetLight("L_end_stair_wash", true, 760.0 * clear * through * (1.0 - 0.42 * entry - 0.25 * descent), 1.0, 0.88, 0.75)
        StageScene.SetLight("L_end_stair_mid", true, 240.0,
                            1.0, 0.83 + 0.050 * entry, 0.67 + 0.10 * entry)
        StageScene.SetLightPos("L_end_stair_deep", 4.71, -0.67, -20.72)
        StageScene.SetLight("L_end_stair_deep", true, (44.0 + 190.0 * descent) * (1.0 - 0.84 * landing) + 30.0 * down, 0.92, 0.85, 0.74)
        local swing = smoothstep((t - 0.16) / 1.28)
        local exit = smoothstep((px - 5.45) / 0.60)
        StageScene.SetLightPos("L_basement_exit", 6.02, -1.33, -20.71)
        StageScene.SetLightAim("L_basement_exit", 0.91, -0.39, 0.22, 78.0, 34.0, 1.48)
        StageScene.SetLight("L_basement_exit", true, lerp(26.0 * through, lerp(200.0, 95.0, swing), exit), 1.00, 0.87, 0.70)
        StageScene.SetPropTint("BasementDoor", 1.10, 0.17, 0.15, 1.0)
        StageScene.SetLightPos("L_end_door_throw", -0.17, 0.40, -20.56)
        StageScene.SetLight("L_end_door_throw", pass < 1.0, (640.0 + 105.0 * afterdust) * (1.0 - pass) * clear * through, 0.86, 0.80, 0.70)
        local scatter = entry * (1.0 - landing)
        local lift = lerp(0.112, 0.022 + 0.025 * low, clear) * (1.0 - entry) + 0.092 * afterdust
        local neutral = 0.014 * entry
        local dusty = math.max(entry, 0.72 * clear)
        local warm = ConceptLoop.back_pool or 0.0
        StageScene.SetFilmicGrade(lerp(0.84, 0.68, scatter), lerp(0.970, 0.95, entry), 0.23 + 0.13 * entry, 0.92,
                                  lerp(0.86, 0.94, entry), 0.97, lerp(1.055, 0.99, entry),
                                  1.11 - 0.11 * entry, 1.08 - 0.09 * entry, 1.04 - 0.08 * entry,
                                  lerp(0.71, 1.05, dusty) * lift + 1.32 * neutral + 0.034 * warm,
                                  lerp(0.88, 0.88, dusty) * lift + 1.02 * neutral + 0.037 * warm,
                                  lerp(1.10, 0.74, dusty) * lift + 0.80 * neutral + 0.040 * warm)
        local adapt = smoothstep((px - 1.25) / 1.56)
        local hall_ev = lerp(-2.04, -2.45, clear) + (0.35 + 0.84 * warm) * warm
        local ev = lerp(hall_ev, lerp(-1.81, -0.53, descent) + 0.55 * adapt * (1.0 - landing), entry)
        StageScene.SetHaze(0.013 + 0.039 * entry, 0.38, 0.75, 7.50, -2.62, 0.68, 0.65, 0.61)
        StageScene.SetGrade(0.96 + 0.04 * entry - 0.05 * descent, 0.98 + 0.02 * descent, 1.03 - 0.06 * entry + 0.04 * descent,
                            ev, 0.76, 0.88, 0.017 + 0.009 * dusty, 0.020 + 0.001 * dusty, 0.027 - 0.010 * dusty, 0.76, true)
        StageScene.SetBloom(1.26 - 0.09 * entry, 1.00, 1.56)
        ConceptLoop.dust_k = descent * (1.0 - 0.30 * down)
        local dust = (0.62 + 0.60 * entry + 3.60 * descent - 3.40 * down) * through
        StageScene.SetVolSmoke(dust, 4.62, -0.65, -20.70, 3.50, 3.25, 0.98, 0.025, -2.62,
                               lerp(0.460, 0.780, entry), lerp(0.345, 0.560, entry), lerp(0.240, 0.395, entry),
                               0.030 + 0.012 * entry + 0.008 * descent - 0.008 * down,
                               0.29, 3.40, ConceptLoop.time * 0.24)
        for k, b in ipairs(M_K.BILLOWS) do
            local g = lerp(0.20 * clear, 0.24 + 0.34 * descent, entry) * through * b[5] * (1.0 - 0.62 * down)
            local drift = math.sin(ConceptLoop.time * 0.31 + 1.9 * k)
            StageScene.SetPuff(k, b[1] + 0.10 * drift, b[2] + 0.06 * math.cos(ConceptLoop.time * 0.27 + k), b[3] + 0.05 * drift, b[4],
                               0.066 * g, 0.041 * g, 0.026 * g, 0.92)
        end
        local red = entry * through * (1.0 + 0.30 * descent)
        StageScene.SetPuff(13, 6.25, -1.25, -20.70, 0.66, 0.013 * red, 0.0012 * red, 0.0010 * red, 0.60)
    end
    local close = px >= 5.72 and py <= -2.49 and math.abs(pz + 20.70) < 0.57
    if state == "closed" and close then
        local seen = StageScene.IsPointInView(6.65, -1.28, -20.70, 1.60, 0.72)
        if seen or StageScene.IsActionPressed() then
            ConceptLoop.basement_door = "opening"
            ConceptLoop.basement_t = 0.0
            StageScene.PlayAudio("panel_latch", {6.55, -1.56, -20.35}, 0.78, false, "")
            Fox.Log(string.format("END_EVENT:basement_door_unlock x=%.3f y=%.3f", px, py))
        end
    elseif state == "opening" then
        if t < 0.16 and t + dt >= 0.16 then
            StageScene.PlayAudio("last_hinge", {6.60, -1.51, -21.03}, 0.88, false, "world")
        end
        t = t + dt
        ConceptLoop.basement_t = t
        local u = smoothstep((t - 0.16) / 1.28)
        StageScene.SetPropTransform("BasementDoor", 6.65, -2.56, -21.10, 0.0, 86.5 * u, 0.0, 1.0, 1.0, 1.0)
        if u >= 1.0 then
            StageScene.SetCollisionOwnerActive("COL_Stairwell_Exit", false)
            ConceptLoop.basement_door = "open"
            Fox.Log("END_EVENT:basement_door_open")
            ConceptLoop.end_fade_started = true
            ConceptLoop.end_fade_t = 0.0
            FadeFunction.SetFadeColor(0, 0, 0, 255)
            FadeFunction.CallFadeOut(0.95)
            Fox.Log(string.format("END_EVENT:fade_started x=%.3f y=%.3f z=%.3f", px, py, pz))
        end
    end
end
function M_K.stop_chase()
    if not ConceptLoop.hsh_chase_active then return end
    ConceptLoop.hsh_chase_active = false
    ConceptLoop.end_run.escaped = 0
    Fox.Log("HSH_EVENT:chase_escaped")
end
M_K.door_line = -17.55
M_K.MIST = {
    {-0.80, 0.16, -1.20, 0.72}, {0.82, 0.18, -0.75, 0.70}, {-0.62, 0.16, 0.75, 0.56},
    {0.74, 0.34, 1.25, 0.66}, {-0.76, 0.42, 1.70, 0.70}, {0.40, 0.10, -1.95, 0.80},
}
M_K.TURN = {
    {"green", 0.72, 1.00, 0.30, 16, 0.80, 0.12, 0.36, 0.22, 0.050},
    {"pink",  1.00, 0.30, 0.78, 46, 0.33, 0.13, 0.20, 0.33, 0.050},
    {"blue",  0.34, 0.40, 1.00, 40, -0.02, 0.16, 1.30, 0.50, 0.040},
}
function M_K.turn_lights(pz)
    local on = 1 - smoothstep((-pz - 9.0) / 3.0)
    StageScene.SetLight("L_end_mouth_spill", on > 0, 2900 * on, 1, 0.94, 0.84)
    StageScene.SetLight("L_end_mouth_floor", on > 0, 760 * on, 1, 0.90, 0.76)
    for k, t in ipairs(M_K.TURN) do
        local g = on * (0.90 + 0.10 * math.sin(ConceptLoop.time * (2.1 + k) + 1.9 * k))
        StageScene.SetLight("L_end_mouth_" .. t[1], on > 0, t[5] * g, t[2], t[3], t[4])
        if ConceptLoop.end_door_state == "wait" then
            StageScene.SetPuff(k, t[6], t[7], t[8], t[9], t[2] * t[10] * g, t[3] * t[10] * g, t[4] * t[10] * g, 0.8 * on)
        end
    end
end
function M_K.chase_mist(z, gain)
    if ConceptLoop.end_door_state ~= "wait" then return end
    local g = gain * smoothstep((1.9 - z) / 1.6)
    for k, b in ipairs(M_K.MIST) do
        local roll = ConceptLoop.time * 0.63 + 1.7 * k
        StageScene.SetPuff(6 + k, b[1] + 0.12 * math.sin(roll), b[2] + 0.05 * math.cos(1.3 * roll), z + b[3], b[4],
                           0.056 * g, 0.066 * g, 0.071 * g, 0.70)
    end
end
function M_K.run_to_door(dt, pz)
    local r = ConceptLoop.end_run
    local previous = ConceptLoop.hsh_chase_dist
    local stride = ConceptLoop.bound_loaded and 1.56 or HSH_STRIDE_M
    local travel
    if not r.landing and pz <= M_K.door_line then
        r.landing = math.max(9, math.ceil((previous + 0.08) / stride)) * stride
        r.from = previous
        r.duration = clamp(1.45 * (r.landing - previous) / r.speed, 0.34, 3.35)
        r.t = 0
        r.slope = math.min(2.1, r.speed * r.duration / (r.landing - previous))
    end
    if r.landing then
        r.t = r.t + dt
        local u = math.min(r.t / r.duration, 1)
        local s = smoothstep(u) + r.slope * u * (1 - u)^2
        travel = lerp(r.from, r.landing, s)
    else
        local distance = math.max(0, -pz - 1.60)
        local advance = clamp((r.last_z - pz) / math.max(dt, 0.001) / HSH_PLAYER_RUN_MPS, 0, 1)
        r.last_z = pz
        r.moving = lerp(r.moving, advance, 1 - math.exp(-dt * 6.2))
        local pace = 2.32 - 0.72 * smoothstep((distance - 2.4) / 7.3)
        local arc = 0.68 * distance + 0.95 * math.sin(math.pi * clamp(distance / 16, 0, 1))
        local advancing = clamp(pace + 0.62 * (arc - previous), 1.04, 2.80)
        local speed = lerp(2.14, advancing, r.moving)
        r.speed = lerp(r.speed, speed, 1 - math.exp(-dt * 7.4))
        travel = previous + dt * r.speed * (1 + 0.082 * math.sin(1.74 * previous) + 0.047 * math.sin(4.35 * previous))
    end
    ConceptLoop.hsh_chase_dist = travel
    local z = 2.60 - travel
    ConceptLoop.hsh_chase_z = z
    M_K.chase_pose(true, z, travel, previous)
    StageScene.SetLightPos("L_end_chaser", 0.10, 2.62, z - 1.75)
    StageScene.SetLightAim("L_end_chaser", -0.05, -0.66, 0.75, 150.0, 10.0, 4.90)
    local dim = r.landing and smoothstep(r.t / r.duration) or 0
    StageScene.SetLight("L_end_chaser", z < 1.0, lerp(860, 220, dim), 0.92, 0.92, 0.88)
    M_K.chase_mist(z, 1)
    if r.landing and r.t >= r.duration then
        r.plant = z
        r.age = r.t - r.duration
        Fox.Log(string.format("HSH_EVENT:planted z=%.3f gap=%.3f", z, z - pz))
    end
end
M_K.SPRAWL = 0.30
function M_K.last_reach(dt, px, pz)
    local r = ConceptLoop.end_run
    r.age = r.age + dt
    local f = r.age * HSH_FPS
    local z = r.plant
    if r.escaped then
        r.escaped = r.escaped + dt
        local watching = StageScene.IsPointInView(0, 0.91, z - 0.94, 17, 0.46)
        if not r.strike and f >= 38 and not watching then
            r.away = (r.away or 0) + dt
            if r.away > 0.30 then r.sprawl = r.plant + M_K.SPRAWL end
        end
        if not r.strike and f >= 38 and (watching or px > 1.15 or pz > -16.5 or r.escaped >= 9) then
            r.strike = 0
            r.lit = px <= 1.15 and pz <= -16.5
            StageScene.PlayAudio("last_scrape", {0, 0.75, z - 1.1}, 0.68, false, "world")
            Fox.Log("HSH_EVENT:far_crawl_started")
        end
    end
    local pool = 0
    local fi = math.min(f, 38)
    if f > 38 then fi = 59 - 21 * math.cos((f - 38) * math.pi / 42) end
    if r.strike then
        r.strike = r.strike + dt
        local frame = r.strike * HSH_FPS
        fi = lerp(fi, 80 + frame, smoothstep(frame / 7))
        local ignition = smoothstep(frame / 13)
        local fall = smoothstep((frame - 35) / 24)
        local peak = 1 - 0.55 * smoothstep((frame - 12) / 17)
        if r.sprawl then
            ignition = smoothstep(frame / 4)
            peak = 1 - 0.56 * smoothstep((frame - 5) / 13) - 0.16 * smoothstep((frame - 24) / 20)
            fall = smoothstep((frame - 74) / 44)
        end
        if r.lit then pool = ignition * peak * (1 - fall) * (StageScene.ReducedFlashing() and 0.45 or 1) end
        if frame >= 23 and not r.impact then
            r.impact = true
            StageScene.PlayAudio("bound_5", {0, 0.08, z - 2.21}, 0.53, false, "world")
        end
    end
    M_K.chase_mist(r.plant, 1 - smoothstep(f / 130))
    local settle = smoothstep(f / 23)
    local retreat = math.max(0, (fi - 156) / HSH_FPS)
    if r.sprawl then
        local frame = r.strike and r.strike * HSH_FPS or 0
        show_hsh_action("hsh_far_crawl", 0, 0, r.sprawl, 180, 2634 + math.min(frame, 47), true)
    elseif retreat > 0 then
        local distance = 2.44 * (retreat - 0.24 * (1 - math.exp(-retreat / 0.24)))
        z = r.plant + distance
        ConceptLoop.hsh_chase_z = z
        M_K.chase_pose(true, z, -distance)
    elseif ConceptLoop.brace_loaded then
        show_hsh_action("hsh_brace", 0, 0, z, 180, fi, true)
        StageScene.SetPropTint("hsh_brace", 1.42, 1.38, 1.28, 1)
    else
        M_K.chase_pose(true, z, 0.13 * math.sin(f * 0.083))
    end
    local shade = 1 - 0.91 * smoothstep((fi - 114) / 50)
    local model = retreat > 0 or not ConceptLoop.brace_loaded
    if r.sprawl then
        local frame = r.strike and r.strike * HSH_FPS or 0
        shade = 1 - 0.60 * smoothstep((frame - 24) / 18) - 0.34 * smoothstep((frame - 74) / 44)
    end
    StageScene.SetPropTint(r.sprawl and "hsh_far_crawl" or model and "hsh_bound" or "hsh_brace", (r.sprawl and 1.44 or 1.42) * shade, (r.sprawl and 1.44 or 1.38) * shade, (r.sprawl and 1.42 or 1.28) * shade, 1)
    if r.sprawl then
        StageScene.SetLightPos("L_end_chaser", 0.70, 2.40, r.sprawl - 2.95)
        StageScene.SetLightAim("L_end_chaser", -0.24, -0.96, 0.10, 100, 26, 7.1)
    else
        StageScene.SetLightPos("L_end_chaser", 0.16, 2.34, r.plant - 1.10)
        StageScene.SetLightAim("L_end_chaser", 0.04, -0.95, -0.30, 118, 18, 7.1)
    end
    local key = lerp(220, 84, settle) * shade + (r.sprawl and 11500 or 39000) * pool
    StageScene.SetLight("L_end_chaser", true, key, 0.80 + 0.20 * pool, 0.86 + 0.08 * pool, 0.98 - 0.14 * pool)
    StageScene.SetLight("L_end_lamp_M1", pool > 0, 3300 * pool, 1, 0.91, 0.78)
    StageScene.SetLight("L_end_lamp_N1", pool > 0, 1050 * pool, 0.90, 0.92, 0.96)
    for _, lamp in ipairs({"S2", "M1", "N1"}) do
        StageScene.SetPropVisible("Lamp_Corridor_" .. lamp .. "_Glass", pool > 0.02)
        StageScene.SetPropTint("Lamp_Corridor_" .. lamp .. "_Glass", 1, 0.96, 0.90, math.min(1, 1.3 * pool))
    end
    if z > 1.8 or (px >= 2.35 and r.escaped) or (r.sprawl and r.strike and r.strike * HSH_FPS > 122) then
        r.finished = true
        hide_all_hsh()
        StageScene.SetLight("L_end_chaser", false, 0, 1, 1, 1)
        StageScene.SetLight("L_end_lamp_M1", false, 0, 1, 1, 1)
        StageScene.SetLight("L_end_lamp_N1", false, 0, 1, 1, 1)
        Fox.Log("HSH_EVENT:far_crawl_finished")
    end
    return pool
end
function M_K.run_lights(dt, pz)
    local e, d = ConceptLoop.end_lights, -pz
    local slam = ConceptLoop.end_leaves
    if d >= 7.05 then e.blink = (e.blink or 0) + dt end
    if (slam[2].t or 0) >= 0.09 or d >= 10.6 then e.out = (e.out or 0) + dt end
    if (slam[3].t or 0) >= M_K.SLAM_TIME or d >= 15.0 then e.far = (e.far or 0) + dt end
    if e.far and e.far > 0.45 and d >= 14.75 then e.strike = (e.strike or 0) + dt end
end
function M_K.lamp_levels()
    local e, calm = ConceptLoop.end_lights, StageScene.ReducedFlashing()
    local function gone(t, tail) return t and 1 - smoothstep(t / (calm and 0.6 or tail)) or 1 end
    local blink = 1
    if e.blink then
        local t = e.blink
        blink = calm and 1 - 0.35 * smoothstep(t / 0.3) * (1 - smoothstep((t - 0.3) / 0.6))
            or 1 - 0.93 * smoothstep(t / 0.05) * (1 - smoothstep((t - 0.21) / 0.10)) - 0.45 * smoothstep((t - 0.36) / 0.03) * (1 - smoothstep((t - 0.40) / 0.05))
    end
    local out = gone(e.out, 0.07)
    local far = gone(e.far, 0.10)
    local strike = 0
    if e.strike then
        local t = e.strike
        strike = smoothstep(t / (calm and 0.5 or 0.10)) * (1 - 0.88 * smoothstep((t - 0.42) / 0.50))
        if not calm then strike = strike * (1 - 0.7 * smoothstep((t - 0.12) / 0.03) * (1 - smoothstep((t - 0.17) / 0.04))) end
        strike = strike * (1 - smoothstep((t - 2.2) / 1.6))
    end
    return blink * out, (0.55 + 0.45 * blink) * far, strike, e.blink and blink * (1 - smoothstep((e.blink - 0.02) / (calm and 0.8 or 0.10))) or 1
end
function M_K.chase_lighting(pz)
    local d = -pz
    local first = smoothstep((d - 1.95) / 3.55)
    local near = smoothstep((d - 14.6) / 2.9)
    local lamps, last, strike, passed = M_K.lamp_levels()
    local e = ConceptLoop.end_lights
    M_K.turn_lights(pz)
    local still = e.out and smoothstep((e.out - 4.0) / 5.0) or 0
    local rise = 0.10 + 0.90 * smoothstep((d - 3.0) / 1.7)
    local cool = 1 - smoothstep((d - 5.0) / 2.4)
    set_end_lamp("Lamp_Corridor_S1", passed > 0.02, 2600 * rise * passed, 1 - 0.28 * cool, 0.94 - 0.06 * cool, 0.80 + 0.20 * cool)
    set_end_lamp("Lamp_Corridor_S2", passed > 0.02, 5400 * rise * passed, 1.00, 0.94, 0.80)
    set_end_lamp("Lamp_Corridor_M1", lamps > 0.02, 8600 * rise * lamps, 1.00, 0.93, 0.76)
    local n1 = math.max(last, 0.12 * strike)
    local dying = 1 - smoothstep((last - 0.15) / 0.5)
    set_end_lamp("Lamp_Corridor_N1", n1 > 0.02, 3700 * (0.4 + 0.6 * rise) * n1, 1.00 - 0.34 * dying, 0.95 - 0.10 * dying, 0.82 + 0.26 * dying)
    for name, k in pairs({ S1 = passed, S2 = passed, M1 = lamps, N1 = math.min(1, n1) }) do
        StageScene.SetPropTint("Lamp_Corridor_" .. name .. "_Glass", 1, 0.97, 0.88, math.min(1, 0.15 + 0.85 * k))
    end
    StageScene.SetLightPos("L_end_south_fill", lerp(-0.12, 0.23, first), 2.04, math.max(-18.4, pz - 1.2))
    StageScene.SetLight("L_end_south_fill", true, lerp(lerp(620, 300, first), 270, near) + 900 * still, 0.80 - 0.16 * near, 0.92 - 0.06 * near, 1.0)
    StageScene.SetLightPos("L_end_door_throw", 0.0, 1.05, math.max(-20.2, pz - 2.1))
    StageScene.SetLight("L_end_door_throw", true, 62 * first, 1.0, 0.84, 0.62)
    StageScene.SetLightPos("L_end_fan_backlight", 0.0, 2.17, -21.20)
    StageScene.SetLightAim("L_end_fan_backlight", 0.0, -0.10, -1.0, 172.0, 60.0, 5.5)
    StageScene.SetLight("L_end_fan_backlight", true, 330, 0.08, 0.34, 1.0)
    StageScene.SetLightPos("L_end_blood_key", 0.28 * near, lerp(2.20, 1.91, near), lerp(-21.55, -18.58, near))
    StageScene.SetLightAim("L_end_blood_key", -0.61 * near, lerp(-0.06, -0.32, near), lerp(1.0, -0.74, near), lerp(168, 140, near), lerp(70, 83, near), lerp(7.0, 8.7, near))
    StageScene.SetLight("L_end_blood_key", true, lerp(900, 520, near), lerp(0.30, 0.34, near), lerp(0.52, 0.55, near), 1.0)
    set_end_fans_dimmed(false)
    for _, side in ipairs({"W", "E"}) do
        StageScene.SetPropVisible("ExhaustFan_Throw_" .. side, true)
        StageScene.SetPropTint("ExhaustFan_Throw_" .. side, 1, 1, 1, side == "E" and 1.0 or 0.55)
    end
    StageScene.SetPropVisible("ExhaustFan_Slats", d > 14)
    StageScene.SetPropTint("ExhaustFan_Slats", 1, 1, 1, 0.8 * smoothstep((d - 14.6) / 1.8))
    StageScene.SetPropVisible("ExhaustFan_HazeCard_Bar", false)
    StageScene.SetPropVisible("end_fan_veil", false)
    StageScene.SetPropVisible("end_smoke_burst", false)
    StageScene.SetPropVisible("end_corner_fog", false)
    StageScene.SetBloom(1.25, 1.90, 1.60)
    StageScene.SetHaze(0.014, 0.59, 0.30, 16.0, 0.0, 0.34, 0.58, 0.91)
    StageScene.SetFilmicGrade(0.84, 0.98, 0.16, 0.96, 0.84, 0.95, 1.04,
                              1.12, 1.13, 1.11, 0.018, 0.022, 0.028)
    local ev = lerp(-3.49, -3.09, first) + 0.25 * still
    StageScene.SetGrade(0.96, 0.99, 1.035, ev, 0.81, 0.88, 0.012, 0.017, 0.026, 0.78, true)
    local run = ConceptLoop.end_run
    local dust = run and run.crossing and (1 - smoothstep(ConceptLoop.phase_t / 0.52)) or 0
    if dust > 0 then
        StageScene.SetVolSmoke(3.12 * dust, 0, 1.40, -3.73, 2.63, 2.36, 2.59, 0.04, 0,
                              0.50, 0.58, 0.67, 0.013, 0.045, 1.46, ConceptLoop.time * 0.42)
    else
        local far = run and run.crossing and smoothstep((ConceptLoop.phase_t - 0.52) / 0.52) or 1
        StageScene.SetVolSmoke(far * 0.85 * (1 - smoothstep((d - 12.2) / 1.7)), 0.08, 1.55, -18.72, 1.42, 1.12, 3.40, 0.01, 0,
                               0.44, 0.64, 0.98, 0.027, 0.97, 1.84, ConceptLoop.time * 0.15)
    end
end
M_K.STRIP = 900
M_K.PLUME = {
    {0.52, 0.80, -20.95, 0.50, 1.00, 0.00}, {0.10, 0.45, -20.70, 0.62, 0.90, 0.12}, {-0.42, 0.62, -21.25, 0.66, 0.85, 0.25},
    {-0.50, 1.50, -21.30, 0.62, 2.10, 0.30}, {-0.30, 0.22, -20.10, 0.58, 0.70, 0.35}, {0.30, 0.18, -20.25, 0.46, 0.55, 0.22},
}
function M_K.plume(fi, age)
    local px = StageScene.GetPlayerPos()
    local rest = 0.34 * (1.0 - 0.94 * smoothstep((fi - 2428) / 83)) * (1.0 - smoothstep((px + 0.10) / 0.70))
    for k, b in ipairs(M_K.PLUME) do
        local g = smoothstep((age - b[6]) / 0.34) * rest * b[5]
        local roll = age * 0.42 + 2.1 * k
        StageScene.SetPuff(6 + k, b[1] + 0.09 * math.sin(roll), b[2] + 0.07 * math.cos(0.8 * roll), b[3], b[4] * (0.72 + 0.28 * smoothstep(age / 1.4)),
                           0.036 * g, 0.045 * g, 0.051 * g, 0.62)
    end
end
function M_K.impact_lighting(fi, fps)
    local age = math.max(0, (fi - 2278) / fps)
    local hit = smoothstep(age / 0.48)
    local settle = smoothstep((fi - 2291) / 53)
    local opening = smoothstep((fi - 2384) / 42)
    local clear = smoothstep((fi - 2427) / 84)
    local warm = ConceptLoop.back_pool or 0
    set_end_fans_dimmed(true)
    if not ConceptLoop.end_gap_ready then StageScene.SetLight("L_end_door_throw", hit < 1, 62 * (1 - hit), 1.0, 0.84, 0.62) end
    StageScene.SetPropVisible("ExhaustFan_HazeCard_Bar", false)
    StageScene.SetPropVisible("ExhaustFan_Throw_W", false)
    StageScene.SetPropVisible("ExhaustFan_Throw_E", false)
    StageScene.SetPropVisible("ExhaustFan_Slats", false)
    StageScene.SetLightPos("L_end_fan_backlight", 0.0, 2.11, -21.39)
    StageScene.SetLightAim("L_end_fan_backlight", 0.19, -0.092, 0.97, 138.0, 75.0, 16.0)
    StageScene.SetLight("L_end_south_fill", hit < 1, 620 * (1 - hit), 0.73, 0.90, 1)
    StageScene.SetLight("L_end_strip", true, M_K.STRIP * hit * (1 - 0.97 * clear), 0.34, 0.60, 1)
    StageScene.SetLight("L_end_fan_backlight", true, 240 * hit - 180 * clear, 0.50 - 0.26 * clear, 0.72 - 0.26 * clear, 0.92 + 0.08 * clear)
    StageScene.SetLightPos("L_end_blood_key", 0.28 - 0.70 * hit, 1.91 - 0.21 * hit, -18.58 - 0.37 * hit)
    StageScene.SetLightAim("L_end_blood_key", -0.61 + 1.45 * hit, -0.32 + 0.08 * hit - 0.58 * clear, -0.74 + 0.28 * hit,
                           140 + 11 * hit, 83 + 13 * hit, 8.7 + 0.8 * hit)
    local key = 1050 - 620 * hit + 620 * settle - 430 * opening - 480 * clear
    StageScene.SetLight("L_end_blood_key", true, key, 0.51 + 0.24 * hit - 0.12 * opening - 0.42 * clear, 0.68 + 0.20 * hit - 0.46 * clear, 0.90 + 0.09 * hit)
    M_K.plume(fi, age)
    if ConceptLoop.end_gap_ready then return end
    local lift = 0.027 + 0.015 * hit + 0.014 * settle + 0.020 * opening - 0.051 * clear
    StageScene.SetFilmicGrade(0.84, 0.98, 0.16 + 0.11 * hit, 0.96 - 0.04 * hit, 0.84, 0.96, 1.05,
                              1.11, 1.08, 1.04, 0.71 * lift, 0.88 * lift, 1.10 * lift)
    StageScene.SetHaze(0.013, 0.59, 0.30, 16 - 6 * hit, 0, 0.48, 0.62, 0.78)
    StageScene.SetBloom(1.25 - 0.23 * hit + 0.18 * warm, 1.90 - 0.39 * hit, 1.60 + 0.32 * hit)
    local ev = -3.09 - 0.22 * hit + 0.55 * settle + 0.50 * opening - 0.19 * clear
    StageScene.SetGrade(0.96, 0.99, 1.03, ev, 0.81 - 0.07 * hit, 0.88, 0.012, 0.016, 0.023, 0.78, true)
    local spread = smoothstep(age / 1.12)
    local density = 0.30 + 0.92 * smoothstep(age / 0.18) - 0.78 * smoothstep((age - 0.48) / 2.72) - 0.52 * smoothstep((fi - 2440) / 80)
    StageScene.SetVolSmoke(0.50 * math.max(0, density), 0.67 - 0.62 * spread, 0.99 - 0.27 * spread, -20.78 + 0.18 * spread,
                           0.58 + 1.20 * spread, 0.91 + 0.55 * spread, 0.73 + 1.10 * spread, 0.30, 0,
                           0.56, 0.65, 0.72, 0.046, 0.51, 2.05, age * 0.29)
end
local function update_end_set(dt, px, py, pz)
    if px < 1.0 and pz > -17.6 then M_K.pass_leaves(px, pz) end
    if pz > -19.0 then M_K.slam_leaves(dt, pz) end
    M_K.run_lights(dt, pz)
    if ConceptLoop.end_lisa_caught then
        if StageScene.IsLisaJumpscarePlaying() then
            return
        end
        ConceptLoop.end_lisa_caught = false
        ConceptLoop.end_in_stairs_prev = false
        enter_end_set(true, ConceptLoop.end_started_with_chase == true)
        FadeFunction.CallFadeIn(0.8)
        Fox.Log("END_EVENT:lisa_jumpscare_respawn")
        return
    end
    local kf = load_end_keyframes()
    local fps = kf.fps or 29.97003
    local fan_speed = lerp(532.0, 268.0, smoothstep((-pz - 11.80) / 5.45))
    local angles = ConceptLoop.end_fan_angles
    for i, hub in ipairs(END_FAN_HUBS) do
        angles[i] = (angles[i] + dt * fan_speed * (0.94 + 0.06 * i)) % 360.0
        StageScene.SetPropTransform(hub.name, hub.x, hub.y, hub.z, 0.0, 0.0, angles[i], 1.0, 1.0, 1.0)
    end
    if StageScene.ConsumeDebugKey("chase_caught") then
        on_chase_caught()
    elseif StageScene.GetConceptFlag("chase_caught") and not ConceptLoop.end_chase_flag_fired then
        ConceptLoop.end_chase_flag_fired = true
        on_chase_caught()
    end
    local returning_light = 0.0
    if ConceptLoop.hsh_grab_active then
        M_K.advance_grab(dt, true, px, pz)
        if not ConceptLoop.hsh_grab_active then return end
    elseif ConceptLoop.hsh_chase_active or ConceptLoop.end_run.escaped then
        local run = ConceptLoop.end_run
        if run.plant and not run.finished then
            returning_light = M_K.last_reach(dt, px, pz)
        elseif not run.finished then
            M_K.run_to_door(dt, pz)
        end
        if not run.escaped and ConceptLoop.hsh_chase_z - pz <= HSH_GRAB_REACH_M and math.abs(px) < 1.1 then
            ConceptLoop.hsh_chase_active = false
            M_K.begin_grab(true)
            StageScene.SetCameraShake(0.65, 0.45)
            StageScene.PlayAudio("arm_sweep_1", {0.0, 1.4, pz + 1.5}, 0.95, false, "world")
        end
    end
    ConceptLoop.back_pool = lerp(ConceptLoop.back_pool or 0.0, returning_light, 1.0 - math.exp(-dt * 11.0))
    local in_stairs = (px >= 1.15)
    local east = StageScene.GetPlayerLook()
    local facing = ConceptLoop.end_gap_ready and smoothstep((east - 0.25) / 0.45) * smoothstep((-pz - 18.6) / 1.2) or 0.0
    local stairs = in_stairs and 1.0 or 0.85 * facing
    local target_fog = {}
    for key, v in pairs(FOG_END_CORRIDOR) do target_fog[key] = lerp(v, FOG_END_STAIRS[key], stairs) end
    local fk = clamp(dt * 2.5, 0.0, 1.0)
    local f = ConceptLoop.fog
    f.dens = lerp(f.dens, target_fog.dens, fk)
    f.r    = lerp(f.r,    target_fog.r,    fk)
    f.g    = lerp(f.g,    target_fog.g,    fk)
    f.b    = lerp(f.b,    target_fog.b,    fk)
    f.near = lerp(f.near, target_fog.near, fk)
    f.far  = lerp(f.far,  target_fog.far,  fk)
    f.lr   = lerp(f.lr,   target_fog.lr,   fk)
    f.lg   = lerp(f.lg,   target_fog.lg,   fk)
    f.lb   = lerp(f.lb,   target_fog.lb,   fk)
    apply_fog(f)
    if in_stairs ~= ConceptLoop.end_in_stairs_prev then
        ConceptLoop.end_in_stairs_prev = in_stairs
        if in_stairs then
            Fox.Log("END_EVENT:entered_stairwell")
            ConceptLoop.look = copy_look(LOOK_END_STAIRS)
            apply_look(ConceptLoop.look, false)
        else
            StageScene.SetBloom(2.15, 1.00, 2.85)
            ConceptLoop.look = copy_look(LOOK_END_CORRIDOR)
            apply_look(ConceptLoop.look, false)
            StageScene.SetGrade(0.95, 1.00, 1.04, -3.46, 0.78, 0.88, 0.030, 0.044, 0.060, 0.82, true)
        end
    end
    if not ConceptLoop.end_lamp_off and pz <= -8.50 then
        ConceptLoop.end_lamp_off = true
        StageScene.PlayAudio("relay_2", {0.0, 2.42, -13.50}, 0.93, false, "world")
        if ConceptLoop.hsh_chase_active then
            ConceptLoop.audio_handles.rise = StageScene.PlayAudio("fan_rise", nil, 0.97, false, "")
        end
        emit_end_hook("on_lamp_off")
    end
    local state = ConceptLoop.end_door_state
    if state == "wait" then
        ConceptLoop.end_smoke_fi = lerp(2125.0, 2271.0, smoothstep((-pz - 8.5) / 9.0))
        if pz <= M_K.door_line and not ConceptLoop.hsh_grab_active then
            ConceptLoop.end_door_state = "flying"
            ConceptLoop.end_door_t = 0.0
            StageScene.SetCollisionOwnerActive("COL_FlyingDoor", false)
            StageScene.SetLight("L_end_door_throw", true, 1220.0, 0.70, 0.85, 1.00)
            StageScene.SetCameraShake(0.22, 0.20)
            StageScene.PlayAudio("door_rush", {-0.75, 1.0, -20.70}, 0.91, false, "world")
            if ConceptLoop.audio_handles.rise then
                StageScene.StopAudio(ConceptLoop.audio_handles.rise, 0.18)
                ConceptLoop.audio_handles.rise = nil
            end
            emit_end_hook("on_flying_door")
        end
    elseif state == "flying" then
        local t = ConceptLoop.end_door_t + dt
        ConceptLoop.end_door_t = t
        local u = clamp(t * fps / 6.0, 0.0, 1.0)
        local arc = math.sin(math.pi * u)
        StageScene.SetPropTransform("FlyingDoor", lerp(-0.995, 0.998, u), 0.060 * arc, -21.10 - 0.140 * arc,
                                    0.0, 44.0 * arc, -2.25 * arc, 1.0, 1.0, 1.0)
        ConceptLoop.end_smoke_fi = 2272.0 + u * 5.99
        if u >= 1.0 then
            StageScene.SetPropVisible("LandingWallInset", false)
            StageScene.SetPropVisible("FlyingDoor", false)
            StageScene.SetPropVisible("WallDoor", true)
            StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetCameraShake(0.52, 0.32)
            StageScene.PlayAudio("flying_impact", {0.98, 1.0, -20.70}, 1.0, false, "")
            StageScene.PlayAudio("door_recoil", nil, 0.62, false, "")
            ConceptLoop.end_door_state = "stuck"
            ConceptLoop.end_door_t = 0.0
            Fox.Log("END_EVENT:door_stuck_on_wall")
        end
    elseif state == "stuck" then
        local t = ConceptLoop.end_door_t + dt
        ConceptLoop.end_door_t = t
        ConceptLoop.end_smoke_fi = math.min(2384.0, 2278.0 + t * fps)
        StageScene.SetLight("L_end_door_throw", true, lerp(1220, 285, smoothstep(t / 0.83)), 0.70, 0.85, 1.00)
        if t * fps >= 106.0 and not ConceptLoop.hsh_grab_active then
            ConceptLoop.end_door_state = "opening"
            ConceptLoop.end_door_t = 0.0
            StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, -0.5, 0.0, 1.0, 1.0, 1.0)
            StageScene.PlayAudio("threshold_echo", {1.26, 1.09, -20.70}, 0.93, false, "world")
            emit_end_hook("on_wall_door_open")
            M_K.stop_chase()
        end
    elseif state == "open" then
        ConceptLoop.end_door_t = math.min(4.0, ConceptLoop.end_door_t + dt)
    elseif state == "opening" then
        ConceptLoop.end_door_t = ConceptLoop.end_door_t + dt
        local frame_f = 2384.0 + ConceptLoop.end_door_t * fps
        local ang = sample_wall_door_angle(frame_f)
        local slit = smoothstep((frame_f - 2384) / 13.5)
        StageScene.SetLight("L_end_door_throw", slit < 1, 285 * (1 - slit), 0.70, 0.85, 1.00)
        M_K.stair_lamp(0, 0, slit)
        StageScene.SetLight("L_end_stair_mid", true, slit * lerp(485, 1330, smoothstep(ang / 62)), 0.93, 0.76, 0.54)
        StageScene.SetLight("L_end_stair_deep", true, slit * 215, 0.90, 0.79, 0.62)
        StageScene.SetPropTint("WallDoor", 1 + 1.33 * slit, 1 + 0.94 * slit, 1 + 0.63 * slit, 1)
        StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, -ang, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropVisible("Doorway_Broken", ang > 0.3)
        ConceptLoop.end_smoke_fi = math.min(2511.0, frame_f)
        if ang >= 62.0 and not ConceptLoop.end_gap_ready then
            ConceptLoop.end_gap_ready = true
            ConceptLoop.gap_frame = frame_f
            StageScene.SetCollisionOwnerActive("COL_WallDoor", false)
            Fox.Log("END_EVENT:stair_gap_clear")
        end
        if frame_f >= 2511.0 then
            ConceptLoop.end_door_state = "open"
            ConceptLoop.end_door_t = 0.0
            Fox.Log("END_EVENT:door_fully_open")
        end
    end
    if state == "wait" or state == "flying" then
        M_K.chase_lighting(pz)
        if state == "flying" then
            local u = clamp((ConceptLoop.end_smoke_fi - 2272) / 6, 0, 1)
            StageScene.SetVolSmoke(0.34 * u, lerp(-0.75, 0.67, u), 0.99, -20.78, 0.58, 0.91, 0.73, 0.38, 0,
                                   0.60, 0.66, 0.73, 0.026, 0.70, 2.1, u)
        end
    else
        M_K.impact_lighting(ConceptLoop.end_smoke_fi, fps)
        if ConceptLoop.end_gap_ready then
            M_K.basement(dt, px, py, pz)
        end
    end
    if ConceptLoop.end_fade_started then
        ConceptLoop.end_fade_t = ConceptLoop.end_fade_t + dt
        if ConceptLoop.end_fade_t >= 1.02 and ConceptLoop.phase ~= "done" then
            StageScene.SetTitleOverlay("", "", 0.0, 0.0, 0.0)
            ConceptLoop.phase = "done"
            StageScene.FinishLoop()
            return
        end
    end
    ConceptLoop.end_pos_log_acc = (ConceptLoop.end_pos_log_acc or 0.0) + dt
    if ConceptLoop.end_pos_log_acc >= 0.15 then
        ConceptLoop.end_pos_log_acc = 0.0
        Fox.Log(string.format("END_POS:x=%.3f,y=%.3f,z=%.3f,door=%s,lamp_off=%d,fade=%d,hand_z=%.3f,gap=%.3f",
            px, py, pz, tostring(ConceptLoop.end_door_state),
            ConceptLoop.end_lamp_off and 1 or 0, ConceptLoop.end_fade_started and 1 or 0,
            ConceptLoop.hsh_chase_z, ConceptLoop.hsh_chase_z - pz))
    end
end
function M_K.play_lens(window_light)
    if ConceptLoop.phase == "jumpscare" then return end
    local chase = ConceptLoop.hsh_chase_active or ConceptLoop.phase == "ambush"
    StageScene.SetDofFocusTarget(false, 0.0, 0.0, 0.0)
    local at_wall = ConceptLoop.phase == "worms" or ConceptLoop.phase == "corridor"
    local dusk = ConceptLoop.end_set_active and ConceptLoop.dust_k or 0
    StageScene.SetDof(true, at_wall and 2.35 or lerp(3.2, 1.1, dusk), at_wall and 9.4 or lerp(7.1, 1.7, dusk), lerp(28.0, 42.0, dusk), at_wall, 1.15)
    StageScene.SetMotionBlur(chase and (1.0 / 105.0) or (1.0 / 144.0))
    local vignette = ConceptLoop.end_set_active and 0.23 or 0.19 - 0.12 * (window_light or 0.0)
    StageScene.SetLens(ConceptLoop.end_set_active and 0.8 or 1.5 + 1.3 * (window_light or 0.0), vignette, 0.085)
end
function ConceptLoop.Update(dt)
    if ConceptLoop.grab_hold then
        ConceptLoop.grab_hold = ConceptLoop.grab_hold - dt
        if ConceptLoop.grab_hold <= 0.00001 then
            StageScene.SetPropVisible("hsh_grab", false)
            ConceptLoop.grab_hold = nil
            ConceptLoop.grab_hold_frame = nil
        else
            StageScene.SetPropAnimFrame("hsh_grab", ConceptLoop.grab_hold_frame + (0.10 - ConceptLoop.grab_hold) * HSH_FPS)
        end
    end
    if ConceptLoop.forced_hold then
        return
    end
    StageScene.SetAirDust((not ConceptLoop.end_set_active)
        and (ConceptLoop.phase == "intro" or ConceptLoop.phase == "ball_loop" or ConceptLoop.phase == "door2_ajar"))
    local m = ConceptLoop.markers
    ConceptLoop.time = ConceptLoop.time + dt
    ConceptLoop.phase_t = ConceptLoop.phase_t + dt
    if ConceptLoop.end_set_active then
        local px, py, pz = StageScene.GetPlayerPos()
        update_end_set(dt, px, py, pz)
        M_K.chase_mix(dt)
        M_K.play_lens()
        return
    end
    if ConceptLoop.spawn_door_rattle_cd > 0.0 then
        ConceptLoop.spawn_door_rattle_cd = ConceptLoop.spawn_door_rattle_cd - dt
    end
    if ConceptLoop.door1_rattle_cd > 0.0 then
        ConceptLoop.door1_rattle_cd = ConceptLoop.door1_rattle_cd - dt
    end
    if ConceptLoop.door2_rattle_cd > 0.0 then
        ConceptLoop.door2_rattle_cd = ConceptLoop.door2_rattle_cd - dt
    end
    if (ConceptLoop.door3_rattle_cd or 0.0) > 0.0 then
        ConceptLoop.door3_rattle_cd = ConceptLoop.door3_rattle_cd - dt
    end
    if ConceptLoop.end_lisa_caught then
        if StageScene.IsLisaJumpscarePlaying() then
            return
        end
        ConceptLoop.end_lisa_caught = false
        ConceptLoop.phase = "chase_toys"
        ConceptLoop.phase_t = 0.0
        ConceptLoop.hsh_grab_active = false
        ConceptLoop.hsh_chase_active = true
        ConceptLoop.hsh_chase_x = -7.6
        ConceptLoop.hsh_chase_dist = 0.0
        apply_toy_shot_lighting({ S06_1I = true })
        StageScene.WarpPlayer(-0.48, 0.0, 16.51, 0.0, -3.5)
        FadeFunction.CallFadeIn(0.8)
        Fox.Log("HSH_EVENT:toy_chase_respawn")
        return
    end
    local px, py, pz = StageScene.GetPlayerPos()
    if (ConceptLoop.phase == "toys" or ConceptLoop.phase == "ambush") and px < -1.05 and pz > 14.5 then
        StageScene.NudgePlayer(-1.05 - px, 0.0)
        px, py, pz = StageScene.GetPlayerPos()
    end
    if pz > 5.65 and pz < 7.10 and px > 0.68 then
        StageScene.NudgePlayer(0.68 - px, 0.0)
        px, py, pz = StageScene.GetPlayerPos()
    end
    local near_door2_zoom = (px >= -0.95 and pz >= 4.70 and pz <= 7.80) and (ConceptLoop.phase == "door2_ajar" or ConceptLoop.phase == "jumpscare")
    local z_target = (ConceptLoop.phase == "jumpscare" and ConceptLoop.p1c_zoom_target) or 3.65
    local _, look_y = StageScene.GetPlayerLook()
    local inspecting = (ConceptLoop.phase == "toys" and not ConceptLoop.shot1g_started) or
                       (ConceptLoop.phase == "corridor" and pz >= 11.50)
    local toy_zoom = inspecting and look_y < -0.26
    local at = ConceptLoop.phase == "jumpscare" and ConceptLoop.phase_t or 0.0
    local creep = near_door2_zoom and at > 0.70 and at < 5.15 and StageScene.IsPointInView(1.62, 0.42, 6.28, 2.8, 0.86)
    StageScene.SetBigZoom(near_door2_zoom or toy_zoom, toy_zoom and 2.15 or z_target, creep and 2.90 or 0.0)
    update_ambient_and_fog(dt, px, py, pz)
    ConceptLoop.p1c_pos_log_acc = (ConceptLoop.p1c_pos_log_acc or 0.0) + dt
    if ConceptLoop.p1c_pos_log_acc >= 0.10 then
        ConceptLoop.p1c_pos_log_acc = 0.0
        Fox.Log(string.format("P1C_POS:x=%.3f,y=%.3f,z=%.3f,phase=%s,open=%.1f", px, py, pz, tostring(ConceptLoop.phase), ConceptLoop.door2_open_deg or 0.0))
    end
    M_K.push_now = {
        spawn = M_K.door_push("spawn", pz < -0.75 and pz > -1.70 and math.abs(px - 0.064) < 0.5, 0.0, -1.0, dt),
        d1 = M_K.door_push("d1", px > 0.45 and px < 0.95 and math.abs(pz - 1.74) < 0.5, 1.0, 0.0, dt),
        d2 = M_K.door_push("d2", px > 0.45 and px < 0.95 and math.abs(pz - 6.38) < 0.5, 1.0, 0.0, dt),
        d3 = M_K.door_push("d3", px > 0.45 and px < 0.95 and math.abs(pz - 9.00) < 0.5, 1.0, 0.0, dt),
    }
    if ConceptLoop.spawn_door_rattle_cd <= 0.0 and ((pz < -0.65 and px > -0.75 and px < 0.85 and StageScene.IsActionPressed()) or M_K.push_now.spawn) then
        M_K.locked_hit(m.spawn_door)
        ConceptLoop.spawn_door_rattle_cd = 1.2
        Fox.Log("P1C_EVENT:spawn_door_locked_rattle")
    end
    local ph_ = ConceptLoop.phase
    local pre_1c = (ph_ == "intro" or ph_ == "ball_loop" or ph_ == "door2_ajar" or ph_ == "jumpscare" or ph_ == "worms")
    if ConceptLoop.door1_rattle_cd <= 0.0 and ((pz > 1.1 and pz < 3.0 and px > 0.1 and StageScene.IsActionPressed()) or M_K.push_now.d1) then
        M_K.locked_hit(m.door1)
        ConceptLoop.door1_rattle_cd = 1.2
        Fox.Log("P1C_EVENT:door1_locked_rattle")
    end
    if ConceptLoop.door2_locked then
        ConceptLoop.door2_open_deg = 0.0
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        if ConceptLoop.door2_rattle_cd <= 0.0 and ((pz > 5.20 and pz < 7.40 and px > -0.20 and StageScene.IsActionPressed()) or M_K.push_now.d2) then
            M_K.locked_hit({m.door2[1], 1.0, 6.38})
            ConceptLoop.door2_rattle_cd = 1.2
            Fox.Log("P1C_EVENT:door2_locked_rattle")
        end
    end
    if (ConceptLoop.door3_rattle_cd or 0.0) <= 0.0 and (not pre_1c) and ((pz > 8.00 and pz < 10.00 and px > 0.05 and StageScene.IsActionPressed()) or M_K.push_now.d3) then
        M_K.locked_hit({1.10, 1.0, 9.00})
        ConceptLoop.door3_rattle_cd = 1.2
        Fox.Log("P1E_EVENT:door3_locked_rattle")
    end
    local burnt = ConceptLoop.phase == "jumpscare" and 0.0 or 1.0 - smoothstep((pz - 7.6) / 2.4)
    M_K.burnt = lerp(M_K.burnt or burnt, burnt, clamp(dt * 3.0, 0.0, 1.0))
    StageScene.SetBurntWhite(M_K.burnt)
    local window_light = 0.0
    if ConceptLoop.phase == "intro" or ConceptLoop.phase == "ball_loop" or ConceptLoop.phase == "door2_ajar" then
        local age = ConceptLoop.reveal_time and (ConceptLoop.time - ConceptLoop.reveal_time) or 0.0
        local settle = smoothstep((age - 0.13) / 1.94)
        local away = smoothstep((pz - 0.78) / 1.90)
        local day = pz < 0.35 and lerp(0.68, 0.30, settle) or sample_curve(M_K.DAY, pz)
        M_K.iris = lerp(M_K.iris or sample_curve(M_K.IRIS, pz), sample_curve(M_K.IRIS, pz), clamp(dt * 1.8, 0.0, 1.0))
        local shade = smoothstep((pz - 2.38) / 1.86)
        local spill = smoothstep((ConceptLoop.door2_open_deg or 0.0) / 42.0)
        StageScene.SetLight("Light_Window1_DaylightKey", true, 3850.0 * day, 0.76, 0.91, 1.00)
        StageScene.SetLight("Light_Window1_SkyBounce", true, 1590.0 * day, 0.74, 0.86, 0.94)
        StageScene.SetVolSmoke(sample_curve(M_K.VEIL, pz) * (1.6 - 0.6 * settle), -0.80, 1.55, 3.10, 0.90, 1.75, 2.60, 0.22, 0,
                               0.66, 0.73, 0.77, 0.030, 0.90, 1.14, ConceptLoop.time * 0.04)
        window_light = 1.0 - smoothstep((pz + 0.28) / 1.62)
        local flood = lerp(4.2, 1.0, settle)
        StageScene.SetPropTint("open_set_glow", 0.84 * flood, 0.89 * flood, 0.94 * flood, 0.68)
        local high = (0.13 + 0.02 * settle) * window_light
        local shade_k = 1.0 - 0.24 * settle * (1.0 - away) + 0.40 * shade
        local lit = 1.0 - smoothstep((pz - 2.2) / 2.4)
        StageScene.SetFilmicGrade(0.86, 0.98 + 0.018 * shade, 0.32 - 0.24 * math.max(window_light, 0.9 * lit), 0.94, 0.84, 0.98, 1.05,
                                  0.99 + high - 0.05 * lit, 1.00 + high + 0.03 * lit, 0.99 + high + 0.10 * lit, 0.016 * shade_k, 0.026 * shade_k, 0.041 * shade_k)
        local glare = 1.0 - smoothstep((pz - 2.6) / 1.2)
        StageScene.SetBloom(0.62 + 0.60 * glare, 1.48 - 0.40 * window_light, 1.45 + 2.6 * glare)
        local back = sample_curve(M_K.BACK, pz)
        StageScene.SetLightPos("L_ambush_flash", 0.72, 1.50, 3.70)
        StageScene.SetLightAim("L_ambush_flash", -0.99, 0.04, 0.06, 140.0, 50.0, 4.4)
        StageScene.SetLightScales("L_ambush_flash", 0.0, 1.0)
        StageScene.SetLight("L_ambush_flash", back > 1.0, back, 0.80, 0.93, 1.00)
        StageScene.SetGrade(0.98, 1.00, 1.02, 1.95 + M_K.iris, 0.54, 0.86, 0.004, 0.007, 0.010, 0.78, false)
        local fill = lerp(0.127, 0.45, smoothstep((pz - 0.15) / 4.6))
        StageScene.SetLightPos("Light_Corridor_MidFill", -0.62, 1.86, 4.75)
        StageScene.SetLightAim("Light_Corridor_MidFill", 0.80, -0.56, 0.22, 134, 60, 6.8)
        StageScene.SetLightPos("L_door2_daylight", -0.62, 1.60, 5.20)
        StageScene.SetLightAim("L_door2_daylight", 0.76, -0.60, 0.26, 134, 60, 5.6)
        StageScene.SetLight("Light_Corridor_MidFill", true, (1450.0 - 318.0 * shade - 585.0 * spill) * fill, 0.66, 0.83, 1.0)
        StageScene.SetLight("L_door2_daylight", true, (1220.0 - 249.0 * spill) * fill, 0.72, 0.87, 1.0)
        StageScene.SetLightPos("Light_Corridor_FarGloom", -0.985, 2.52, 1.86)
        StageScene.SetLightAim("Light_Corridor_FarGloom", 0.02, -0.48, 0.88, 158.0, 104.0, 2.1)
        StageScene.SetLight("Light_Corridor_FarGloom", true, 260.0, 0.88, 0.97, 1.00)
        StageScene.SetLightPos("Light_Window1_FloorBounce", -0.25, 1.52, 8.58)
        StageScene.SetLightAim("Light_Window1_FloorBounce", 0.18, -0.31, 0.93, 160, 100, 4.85)
        StageScene.SetLight("Light_Window1_FloorBounce", true, 106, 0.50, 0.67, 0.90)
        if spill > 0.0 then
            StageScene.SetLightPos("L_door2_room", 1.83, 1.41, 6.18)
            StageScene.SetLightAim("L_door2_room", 0.13, -0.98, 0.01, 58.0, 31.0, 2.24)
            StageScene.SetLight("L_door2_room", true, 4.0 * spill, 0.54, 0.70, 0.88)
        end
    end
    if ConceptLoop.phase == "intro" or ConceptLoop.phase == "ball_loop" then
        local ambient = 135.0 * (1.0 - smoothstep((pz - 1.35) / 1.65))
        StageScene.SetLightPos("L_seg1_ambient", 0.00, 1.55, -0.55)
        StageScene.SetLight("L_seg1_ambient", ambient > 0.1, ambient, 0.68, 0.84, 0.98)
        if ConceptLoop.phase == "intro" then
            local fi = ConceptLoop.phase_t * (30000.0 / 1001.0)
            if not ConceptLoop.intro_x then ConceptLoop.intro_x, ConceptLoop.intro_z = px, pz end
            local moving = (px - ConceptLoop.intro_x)^2 + (pz - ConceptLoop.intro_z)^2 > 0.0025
            if fi < 78.0 and not moving and not StageScene.IsActionPressed() then
                StageScene.SetTitleOverlay("P.T.", "Concept movie", 1.0 - smoothstep((fi - 27.0) / 21.0), 0.0)
            else
                StageScene.SetTitleOverlay("", "", 0.0, 0.0)
                ConceptLoop.reveal_time = ConceptLoop.time
                ConceptLoop.phase = "ball_loop"
                ConceptLoop.phase_t = 0.0
            end
        end
        if update_ball_cycle(dt, pz) then
            ConceptLoop.phase = "door2_ajar"
            ConceptLoop.phase_t = 0.0
            Fox.Log("P1B_EVENT:ball_settled")
        end
    elseif ConceptLoop.phase == "door2_ajar" then
        local ajar_deg = ConceptLoop.child_head_enabled and sample_curve(M_K.DOOR_OPEN, 777.0) or 42.0
        ConceptLoop.door2_open_deg = ajar_deg
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -ajar_deg, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropVisible("purple_ball", true)
        local bx, by, bz = 1.54, 0.095, 6.20
        if ConceptLoop.child_head_enabled then
            bx, by, bz = sample_fig1c_ball_pos(777.0)
        end
        local end_angle = ConceptLoop.child_head_enabled and math.deg((bx - 1.20) / 0.095) or 0.0
        StageScene.SetPropTransform("purple_ball", bx, by, bz, 0.0, 0.0, end_angle, 1.0, 1.0, 1.0)
        local dx_d2 = px - 1.10
        local dz_d2 = pz - 6.25
        local dist_d2 = math.sqrt(dx_d2 * dx_d2 + dz_d2 * dz_d2)
        local _, _, _, _, pitch_deg = StageScene.GetPlayerLook()
        local close_to_d2 = (dist_d2 <= 2.0 and pz >= 5.15 and pz <= 7.40)
        local clear = true
        if close_to_d2 and ConceptLoop.child_head_enabled then
            local hx, _, hz = m_headw(888.0)
            local theta = math.rad(ajar_deg)
            local edge_x = m.door2[1] + 0.80 * math.sin(theta) - 0.059 * math.cos(theta)
            local edge_z = m.door2[3] - 0.80 * math.cos(theta) - 0.059 * math.sin(theta)
            local at_jamb = pz + (hz - pz) * (1.39 - px) / math.max(0.01, hx - px)
            local at_leaf = pz + (bz - pz) * (edge_x - px) / math.max(0.01, bx - px)
            clear = at_jamb >= 6.025 and at_leaf <= edge_z + 0.005
        end
        local near = (ConceptLoop.door2_near or 0.0) + (close_to_d2 and dt or 0.0)
        ConceptLoop.door2_near = near
        local patient = smoothstep((near - 4.0) / 4.0)
        local looking_down_into_gap = (clear or near >= 16.0) and pitch_deg <= lerp(-8.0, 25.0, patient)
            and (StageScene.IsPointInView(bx, by + 0.14, bz, 3.45, 0.958)
                 or (near >= 8.0 and StageScene.IsPointInView(1.12, 1.00, 6.42, 3.45, 0.80)))
        local call = ConceptLoop.door2_call or 14.0
        if ConceptLoop.phase_t >= call and ConceptLoop.door2_watch <= 0.0 then
            ConceptLoop.door2_call = ConceptLoop.phase_t + 11.0
            ConceptLoop.door2_calls = (ConceptLoop.door2_calls or 0) + 1
            StageScene.PlayAudio("floor_tap_" .. (1 + ConceptLoop.door2_calls % 3), {bx, by, bz}, 0.90, false, "world")
            Fox.Log("P1B_EVENT:ball_calls")
        end
        if close_to_d2 and looking_down_into_gap then
            ConceptLoop.door2_watch = ConceptLoop.door2_watch + dt
        else
            ConceptLoop.door2_watch = 0.0
        end
        if not ConceptLoop.p1c_played and ConceptLoop.door2_watch >= 0.11 then
            StageScene.SetVolSmoke(0.0)
            StageScene.SetPropTint("open_set_glow", 0.84, 0.89, 0.94, 0.68)
            ConceptLoop.p1c_played = true
            ConceptLoop.phase = "jumpscare"
            ConceptLoop.phase_t = 0.0
            ConceptLoop.p1c_flash_prev = false
            ConceptLoop.p1c_slam_pushed = false
            ConceptLoop.p1c_fired = {}
            Fox.Log("P1C_EVENT:p1c_started")
        end
    elseif ConceptLoop.phase == "jumpscare" then
        local jt = ConceptLoop.phase_t
        update_phase1c_live(dt, jt, px, pz)
        local end_dur = (939.0 - 777.0) / 29.97 + 0.04
        if jt >= end_dur then
            ConceptLoop.door2_locked = true
            ConceptLoop.door2_open_deg = 0.0
            StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetLight("L_door2_room", false, 0.0, 1.00, 0.94, 0.84)
            StageScene.SetLight("L_door2_front", false, 0.0, 1.00, 0.95, 0.86)
            StageScene.SetLight("L_1c_gloss", false, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetLight("L_door2_p1c_fill", false, 0.0, 0.86, 0.94, 0.98)
            StageScene.SetPropVisible("p1c_figure_anim", false)
            hide_fig1c_props()
            if ConceptLoop.child_head_loaded then
                StageScene.SetPropVisible("child_head", false)
                StageScene.SetPropAnimPlayback("child_head", false, 1.0, true)
            end
            StageScene.SetPropVisible("purple_ball", false)
            StageScene.SetLook("concept", 1.0)
            ConceptLoop.look = copy_look(LOOK_1E)
            M_K.look_1d(939.0)
            ConceptLoop.phase = "worms"
            ConceptLoop.phase_t = 0.0
            Fox.Log("P1C_EVENT:p1c_finished")
        end
    elseif ConceptLoop.phase == "worms" then
        M_K.look_1d(939.0 + ConceptLoop.phase_t * 29.97003)
        if StageScene.IsPointInView(1.12, 1.00, 6.42, 2.6, 0.80) then
            StageScene.SetDofFocusTarget(true, 1.12, 1.00, 6.42)
        end
        if pz < 5.2 then
            local wb = clamp((5.2 - pz) / 3.0, 0.0, 1.0)
            StageScene.SetLightPos("L_seg1_ambient", 0.00, 1.55, -0.55)
            StageScene.SetLight("L_seg1_ambient", true, wb * 260.0, 0.66, 0.84, 0.98)
            StageScene.SetLightPos("L_door2_front", 0.00, 1.75, -0.25)
            StageScene.SetLightAim("L_door2_front", 0.0, -0.22, 0.97, 150.0, 100.0, 8.5)
            StageScene.SetLight("L_door2_front", true, wb * 220.0, 0.66, 0.84, 0.98)
        else
            StageScene.SetLight("L_seg1_ambient", false, 0.0, 0.66, 0.84, 0.98)
            StageScene.SetLight("L_door2_front", false, 0.0, 0.66, 0.84, 0.98)
            StageScene.SetLight("L_1c_gloss", false, 0.0, 1.0, 1.0, 1.0)
        end
        local WORMS_QUIET = (978.0 - 939.0) / 29.97003
        local wt = ConceptLoop.phase_t - WORMS_QUIET
        if wt < 0.0 then
            apply_swarm_frame(996.0 + wt * 29.97003, 0.0)
        else
            local swarm_fi = 996.0 + wt * 29.97003
            if not ConceptLoop.worms_audio_started then
                StageScene.SetCollisionOwnerActive("COL_SchoolThreshold", false)
                Fox.Log("P1C_EVENT:threshold_open")
                if ConceptLoop.audio_handles.draft then
                    StageScene.StopAudio(ConceptLoop.audio_handles.draft, 0.8)
                    ConceptLoop.audio_handles.draft = nil
                end
                ConceptLoop.worms_audio_started = true
                ConceptLoop.swarm_start = ConceptLoop.time - wt
                StageScene.PlayAudio("worms_skitter", {1.05, 1.2, 6.2}, 0.56, false, "world")
                local a = ConceptLoop.audio_handles
                a.worms = StageScene.PlayAudio("nest_walls", nil, 0.55, true, "")
                a.left = StageScene.PlayAudio("plaster_left", {1.01, 1.41, 7.61}, 0.46, true, "world")
                a.right = StageScene.PlayAudio("plaster_right", {-0.91, 1.78, 10.26}, 0.12, true, "world")
                Fox.Log("P1C_EVENT:worms_burst_started")
            end
            if not apply_swarm_frame(swarm_fi, 0.0) then
                if wt >= 0.90 then
                    StageScene.SetPropVisible("wall_worms", true)
                    StageScene.SetPropVisible("wall_swarms", false)
                    local wriggle = math.sin(ConceptLoop.time * 18.0) * 0.008
                    StageScene.SetPropTransform("wall_worms", 0.0, wriggle, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
                end
            end
        end
        if wt >= 3.6 or (wt >= 0.0 and pz > 6.67) then
            ConceptLoop.swarm_time = wt
            ConceptLoop.phase = "corridor"
            ConceptLoop.phase_t = 0.0
        end
    elseif ConceptLoop.phase == "corridor" then
        local ready = Clockwork.hall(dt, pz, (ConceptLoop.swarm_time or 3.6) + ConceptLoop.phase_t)
        local at_turn = pz > 14.5 or (px < -1.1 and pz > 13.8)
        if ready and at_turn and not StageScene.IsPointInView(0, 1.40, 10.7, 12, 0.44) then
            StageScene.SetPropVisible("wall_worms", false)
            StageScene.SetPropVisible("wall_swarms", false)
            StageScene.SetPropVisible("open_set_haze", false)
            StageScene.SetPropVisible("open_set_glow", false)
            StageScene.SetPropVisible("open_set_door2_haze", false)
            StageScene.SetLight("L_toy_robot", false, 0.0, 0.80, 0.42, 1.00)
            ConceptLoop.shot1g_started = false
            ConceptLoop.shot1g_gaze = 0.0
            ConceptLoop.shot1g_fi = 1700.0
            ConceptLoop.shot1g_flash_logged = false
            ConceptLoop.shot1g_retract_logged = false
            ConceptLoop.shot1g_collapse_logged = false
            ConceptLoop.shot1g_sprawled_logged = false
            ConceptLoop.phase = "toys"
            ConceptLoop.phase_t = 0.0
        end
    elseif ConceptLoop.phase == "toys" then
        local reveal = ConceptLoop.shot1g_started and 1.0 or smoothstep((pz - 15.22) / 0.59)
        ConceptLoop.toy_reveal = lerp(ConceptLoop.toy_reveal or 0.0, reveal, 1 - math.exp(-dt * 3.6))
        if not ConceptLoop.toy_chuckle and not ConceptLoop.shot1g_started and pz >= 14.84 then
            local study = Clockwork.face_x and
                StageScene.IsPointInView(Clockwork.face_x, 0.34, Clockwork.face_z, 4.3, 0.958)
            if study or pz >= 15.22 then
                ConceptLoop.toy_chuckle = true
                ConceptLoop.audio_handles.chuckle = StageScene.PlayAudio(
                    study and "toy_chuckle" or "toy_answer",
                    {Clockwork.face_x or -1.8, 0.34, Clockwork.face_z or 16.65}, 0.55, false, "world")
                Fox.Log("TOY_EVENT:chuckle")
            end
        end
        if not ConceptLoop.shot1g_started then
            local ox, oz = SHOT1G_ORIGIN[1], SHOT1G_ORIGIN[3]
            local ray = clamp((px + 0.94) / math.max(0.01, px - ox), 0, 1)
            local clear = lerp(pz, oz, ray) >= 15.59
            local waited = (ConceptLoop.shot1g_wait or 0.0) + (clear and dt or 0.0)
            ConceptLoop.shot1g_wait = waited
            local looking = clear and StageScene.IsPointInView(ox, 0.94, oz, 6.8, lerp(0.965, 0.80, smoothstep((waited - 6.0) / 6.0)))
            if looking and not ConceptLoop.room_mix.intake then
                ConceptLoop.room_mix.intake = true
                StageScene.PlayAudio("intake_rise", nil, 0.59, false, "")
            end
            local dwell = ConceptLoop.shot1g_gaze or 0.0
            ConceptLoop.shot1g_gaze = looking and (dwell + dt) or 0.0
            local idle_fi = 1757.0 + 14.5 * math.sin(ConceptLoop.phase_t * 1.52)
            apply_shot1g_frame(idle_fi, true)
            if ConceptLoop.shot1g_gaze >= 0.32 then
                ConceptLoop.shot1g_started = true
                Clockwork.brake_time = ConceptLoop.time + 1.76
                ConceptLoop.kneel_collapsed = true
                ConceptLoop.collapse_t = 0.0
                ConceptLoop.shot1g_idle = idle_fi
                ConceptLoop.shot1g_fi = idle_fi
                local audio = ConceptLoop.audio_handles
                if audio.chuckle and audio.chuckle ~= 0 then
                    StageScene.StopAudio(audio.chuckle, 0.57)
                    audio.chuckle = nil
                end
                audio.collapse = StageScene.PlayAudio("pull_free", {ox, 0.81, oz}, 0.8, false, "")
                Fox.Log(string.format("S1G_EVENT:gaze x=%.2f z=%.2f", px, pz))
            end
        else
            ConceptLoop.collapse_t = ConceptLoop.collapse_t + dt
            local t = ConceptLoop.collapse_t
            local prev = ConceptLoop.shot1g_fi
            local fi = t < 0.64 and sample_curve({
                {0.00, ConceptLoop.shot1g_idle}, {0.34, 1784.0}, {0.64, 1793.0},
            }, t) or math.min(1873.0, 1793.0 + (t - 0.64) * SHOT1G_FPS)
            ConceptLoop.shot1g_fi = fi
            apply_shot1g_frame(fi, true)
            if fi >= 1793.0 and not ConceptLoop.shot1g_flash_logged then
                ConceptLoop.shot1g_flash_logged = true
                Fox.Log("S1G_EVENT:flash_start")
            end
            if fi >= 1806.0 and not ConceptLoop.shot1g_retract_logged then
                ConceptLoop.shot1g_retract_logged = true
                StageScene.PlayAudio("retract", {SHOT1G_ORIGIN[1], 1.30, SHOT1G_ORIGIN[3]}, 0.28, false, "world")
                Fox.Log("S1G_EVENT:slug_retract")
            end
            if fi >= 1812.0 and not ConceptLoop.shot1g_collapse_logged then
                ConceptLoop.shot1g_collapse_logged = true
                Fox.Log("S1G_EVENT:child_collapse")
            end
            local x, z = SHOT1G_ORIGIN[1], SHOT1G_ORIGIN[3]
            if prev < 1824.25 and fi >= 1824.25 then
                StageScene.PlayAudio("cloth_1", {x - 0.349, 0.04, z - 0.009}, 0.55, false, "world")
                Fox.Log("S1G_EVENT:hand_contact")
            end
            if prev < 1829.33 and fi >= 1829.33 then
                StageScene.PlayAudio("cloth_2", {x + 0.066, 0.06, z - 0.597}, 0.96, false, "world")
                Fox.Log("S1G_EVENT:forearm_contact")
            end
            if fi >= 1834.17 and not ConceptLoop.shot1g_sprawled_logged then
                ConceptLoop.shot1g_sprawled_logged = true
                StageScene.PlayAudio("cloth_3", {x + 0.413, 0.04, z - 0.199}, 0.55, false, "world")
                StageScene.PlayAudio("floor_echo", nil, 0.79, false, "")
                Fox.Log("S1G_EVENT:child_sprawled")
            end
        end
        if ConceptLoop.shot1g_started and ConceptLoop.collapse_t >= 3.36 then
            if ConceptLoop.audio_handles.collapse then
                StageScene.StopAudio(ConceptLoop.audio_handles.collapse, 0.43)
                ConceptLoop.audio_handles.collapse = nil
            end
            ConceptLoop.phase = "ambush"
            ConceptLoop.phase_t = 0.0
            ConceptLoop.hsh_ambush_stage = "loom"
            ConceptLoop.hsh_ambush_fi = 1874.0
            ConceptLoop.hsh_reach_anchor_x = clamp(px, -1.05, 0.64)
            StageScene.SetPropVisible("kneeling_figure", false)
            if ConceptLoop.child_body_loaded then
                StageScene.SetPropVisible("child_body", false)
            end
            StageScene.SetPropVisible("shadow_mass", false)
            if ConceptLoop.shot1g_loaded then
                local sc = SHOT1G_CHILD_SCALE
                StageScene.SetPropVisible("child_kneel", true)
                StageScene.SetPropTransform("child_kneel", SHOT1G_ORIGIN[1], SHOT1G_ORIGIN[2], SHOT1G_ORIGIN[3], 0.0, SHOT1G_YAW, 0.0, sc, sc, sc)
                StageScene.SetPropAnimFrame("child_kneel", 1873.0)
                StageScene.SetPropVisible("slug", false)
                Fox.Log("S1G_EVENT:child_sprawled_in_loom")
            end
            StageScene.SetLight("L_1g_flash", false, 0.0, 1.00, 0.90, 0.76)
            StageScene.SetLight("Light_1G_WarmFlash_Spot", false, 0.0, 1.00, 0.78, 0.48)
            StageScene.SetLight("L_1g_slug_olive", false, 0.0, 0.28, 0.56, 0.18)
            StageScene.SetPropVisible("giant_hand", false)
            StageScene.SetPropVisible("giant_monster", false)
            ensure_hsh_loaded(false)
            show_hsh_loom(1874.0)
            ConceptLoop.audio_handles.loom = StageScene.PlayAudio("arm_loom", nil, 0.88, false, "")
            StageScene.SetCameraShake(0.45, 0.35)
            Fox.Log("HSH_EVENT:loom_started")
        end
    elseif ConceptLoop.phase == "ambush" then
        if ConceptLoop.hsh_ambush_stage == "loom" then
            ConceptLoop.hsh_ambush_fi = ConceptLoop.hsh_ambush_fi + dt * (HSH_FPS * 0.72)
            local fi = clamp(ConceptLoop.hsh_ambush_fi, 1874.0, 1886.0)
            show_hsh_loom(fi)
            local u = smoothstep((fi - 1874) / 12)
            local fl = smoothstep((fi - 1874) / 3.4) * (1 - smoothstep((fi - 1877.4) / 8.6))
            if StageScene.ReducedFlashing() then fl = fl * 0.25 end
            apply_toy_shot_lighting({ S05_1H = true })
            apply_look(LOOK_HSH_LOOM, false)
            StageScene.SetLight("Light_Corridor_1G_LeftWallFill", true, lerp(133, 105, u), 0.50, 0.64, 0.92)
            StageScene.SetLight("Light_1H_DoorwayFlash", true, fl * 420, 1, 0.90, 0.72)
            local rise = smoothstep((fi - 1874) / 1.6) * (1 - 0.86 * smoothstep((fi - 1877) / 2.2)) + 0.30 * smoothstep((fi - 1881) / 2.4) * (1 - smoothstep((fi - 1884.6) / 1.8))
            if StageScene.ReducedFlashing() then rise = rise * 0.25 end
            StageScene.SetLightPos("L_ambush_flash", -5.02, 2.74, 16.92)
            StageScene.SetLightAim("L_ambush_flash", -0.30, -0.93, -0.16, 128, 40, 2.9)
            StageScene.SetLight("L_ambush_flash", true, rise * 640, 1, 0.80, 0.52)
            StageScene.SetLightPos("Light_1G_WarmFlash_Spot", -4.10, 2.74, 16.52)
            StageScene.SetLightAim("Light_1G_WarmFlash_Spot", 0.06, -0.99, -0.02, 66.0, 22.0, 4.20)
            StageScene.SetLight("Light_1G_WarmFlash_Spot", true, rise * 1250, 1, 0.84, 0.62)
            StageScene.SetLight("Light_Toy_1G_Violet", true, lerp(83, 310, u), 0.68, 0.22, 1)
            StageScene.SetLight("Light_Toy_1G_UFO2", true, lerp(94, 250, u), 0.64, 0.20, 1)
            StageScene.SetGrade(0.96, 0.98 - 0.08 * u, 1.04, 0.24 - 0.46 * u + 0.09 * fl, 0.56, 0.90,
                                0.014 - 0.009 * u, 0.016 - 0.012 * u, 0.026 - 0.014 * u, 0.82, true)
            if ConceptLoop.hsh_ambush_fi >= 1886.5 then
                ConceptLoop.hsh_ambush_stage = "tumble"
                ConceptLoop.hsh_ambush_fi = 1887.0
                hide_all_hsh()
                StageScene.SetLight("Light_1G_WarmFlash_Spot", false, 0.0, 1.00, 0.84, 0.62)
                StageScene.SetCameraShake(0.55, 0.85)
                Fox.Log("HSH_EVENT:tumble_dark_started")
            end
        elseif ConceptLoop.hsh_ambush_stage == "tumble" then
            ConceptLoop.hsh_ambush_fi = ConceptLoop.hsh_ambush_fi + dt * HSH_FPS
            hide_all_hsh()
            local tail = smoothstep((ConceptLoop.hsh_ambush_fi - 1887) / 11)
            local fade = 1 - smoothstep((ConceptLoop.hsh_ambush_fi - 1908) / 11)
            apply_toy_shot_lighting({ S05_1H = true })
            StageScene.SetLight("L_ambush_flash", false, 0.0, 0.60, 0.25, 1.00)
            StageScene.SetLight("Light_Corridor_FarGloom", fade > 0, 150 * fade, 0.27, 0.34, 1.0)
            StageScene.SetLight("Light_Corridor_1G_LeftWallFill", true, 105.0 * fade, 0.48, 0.58, 0.92)
            StageScene.SetLight("Light_Toy_1G_Violet", true, lerp(310, 210, tail) * fade + 80 * (1 - fade), 0.60, 0.26, 1.00)
            StageScene.SetLight("Light_Toy_1G_UFO2",   true, lerp(250, 130, tail) * fade, 0.56, 0.26, 1.00)
            StageScene.SetPropVisible("toy_set_haze_purple", true)
            StageScene.SetPropTint("toy_set_haze_purple", 0.70, 0.44, 1.00, 0.50 * tail * fade)
            StageScene.SetLens(1.15, 0.45, 0.48)
            StageScene.SetBloom(1.75, 0.64, 2.40)
            StageScene.SetGrade(0.94, 0.90, 1.08, -0.22, 0.56, 0.90, 0.005, 0.004, 0.012, 0.86, true)
            if ConceptLoop.hsh_ambush_fi >= 1918.5 then
                ConceptLoop.hsh_ambush_stage = "hand_reach"
                ConceptLoop.hsh_ambush_fi = 1919.0
                ConceptLoop.hsh_reach_anchor_x = clamp(px, -1.05, 0.64)
                StageScene.SetCameraShake(0.60, 0.40)
                Fox.Log("HSH_EVENT:hand_reach_started")
            end
        elseif ConceptLoop.hsh_ambush_stage == "hand_reach" then
            local before = ConceptLoop.hsh_ambush_fi
            ConceptLoop.hsh_ambush_fi = ConceptLoop.hsh_ambush_fi + dt * HSH_FPS
            local fi = clamp(ConceptLoop.hsh_ambush_fi, 1919.0, 1963.0)
            if before < 1945 and fi >= 1945 then
                StageScene.PlayAudio("wrist_sweep", {ConceptLoop.hsh_reach_anchor_x - 1.04, 0.65, 16.55},
                                     0.60, false, "world")
            end
            M_K.show_reach(fi)
            if fi >= 1963.0 then
                if ConceptLoop.shot1g_loaded then
                    StageScene.SetPropVisible("child_kneel", false)
                    StageScene.SetPropVisible("slug", false)
                end
                StageScene.SetLight("L_ambush_flash", false, 0.0, 0.86, 0.94, 0.98)
                StageScene.SetLight("Light_1G_WarmFlash_Spot", false, 0.0, 1.0, 0.93, 0.78)
                ConceptLoop.phase = "chase_toys"
                ConceptLoop.phase_t = 0.0
                ConceptLoop.hsh_chase_active = true
                ConceptLoop.hsh_chase_x = ConceptLoop.hsh_reach_anchor_x - 3.18
                ConceptLoop.hsh_chase_dist = 0.0
                M_K.chase_pose(false, ConceptLoop.hsh_chase_x, 0.0, -0.01)
                ConceptLoop.audio_handles.lunge = StageScene.PlayAudio("arm_lunge", nil, 0.74, false, "")
                Fox.Log("HSH_EVENT:toy_chase_started")
            end
        end
    elseif ConceptLoop.phase == "chase_toys" then
        apply_toy_shot_lighting({ S06_1I = true })
        apply_s06_1i_chase_look()
        local stride = smoothstep(ConceptLoop.hsh_chase_dist / 1.56)
        local entry = smoothstep(ConceptLoop.phase_t / 0.47)
        StageScene.SetLight("Light_1I_CorridorFill", true, 28 + 72 * entry + 205 * stride, 0.68, 0.76, 0.86)
        StageScene.SetLight("Light_1I_Doorway1E_Spill", true, 180 + 2070 * entry + 1350 * stride, 1, 0.96, 0.86)
        StageScene.SetFilmicGrade(0.83, 0.98, 0.34, 0.96, 0.89, 0.96, 1.04, 1.02, 1.00, 0.94,
                                  0.046, 0.058, 0.067)
        local step_m = HSH_CHASE_SPEED_MPS * lerp(0.32, 1.0, stride) * dt
        ConceptLoop.hsh_chase_x = ConceptLoop.hsh_chase_x + step_m
        ConceptLoop.hsh_chase_dist = ConceptLoop.hsh_chase_dist + step_m
        M_K.chase_pose(false, ConceptLoop.hsh_chase_x, ConceptLoop.hsh_chase_dist, ConceptLoop.hsh_chase_dist - step_m)
        local fx, _, _, yaw, pitch = StageScene.GetPlayerLook()
        local dx, dz = px - ConceptLoop.hsh_chase_x, pz - 16.5357
        local straight = px >= -0.80 and pz <= 15.49
        local side = px >= 0.42 and fx > 0.58
        if straight or side then
            local lateral = straight and px or dz
            local relative = (yaw + (straight and 0 or 90) + 180) % 360 - 180
            hide_all_hsh()
            ConceptLoop.hsh_chase_active = false
            enter_end_set(true, true, { x = clamp(lateral, -0.52, 0.52), yaw = relative, pitch = pitch })
        elseif dx * dx + dz * dz <= HSH_GRAB_REACH_M * HSH_GRAB_REACH_M then
            ConceptLoop.phase = "hsh_grab"
            ConceptLoop.phase_t = 0.0
            ConceptLoop.hsh_chase_active = false
            M_K.begin_grab(false)
            StageScene.SetCameraShake(0.65, 0.45)
            StageScene.PlayAudio("arm_sweep_2", {px - 1.5, 1.4, 16.5357}, 0.95, false, "world")
        end
    elseif ConceptLoop.phase == "hsh_grab" then
        M_K.advance_grab(dt, false, px, pz)
    elseif ConceptLoop.phase == "sprint" then
        local f1 = 380.0 + 110.0 * math.sin(ConceptLoop.time * 9.0)
        local f2 = 320.0 + 95.0 * math.cos(ConceptLoop.time * 7.2)
        StageScene.SetLight("L_seg3_bulb1", true, f1, 0.92, 0.96, 1.00)
        StageScene.SetLight("L_seg3_bulb2", true, f2, 0.92, 0.96, 1.00)
        if not ConceptLoop.basement_opened and pz < 5.0 then
            ConceptLoop.basement_opened = true
            ConceptLoop.bdoor_t = 0.0
            StageScene.PlayAudio("hinge_basement", {m.bdoor[1], 1.0, 1.80}, 1.0, false, "world")
        end
        if ConceptLoop.basement_opened then
            ConceptLoop.bdoor_t = ConceptLoop.bdoor_t + dt
            local ang = lerp(0.0, -82.0, smoothstep(ConceptLoop.bdoor_t / 1.3))
            StageScene.SetPropTransform("basement_door", m.bdoor[1], m.bdoor[2], m.bdoor[3], 0.0, ang, 0.0, 1.0, 1.0, 1.0)
        end
        if not ConceptLoop.monster_rushing and pz < 4.0 then
            ConceptLoop.monster_rushing = true
            ConceptLoop.monster_z = 13.5
            StageScene.SetPropVisible("giant_monster", true)
            StageScene.SetPropTransform("giant_monster", -13.40, 0.0, ConceptLoop.monster_z, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            StageScene.PlayAudio("monster_rush", {-13.40, 0.90, 9.5}, 1.0, false, "Play_sfx_door_struck_01")
            ConceptLoop.audio_handles.stairs = StageScene.PlayAudio("understairs", {-17.0, -1.5, 1.8}, 0.85, true, "")
        end
        if ConceptLoop.monster_rushing then
            ConceptLoop.monster_z = math.max(2.40, ConceptLoop.monster_z - dt * 4.4)
            local bob = math.abs(math.sin(ConceptLoop.time * 10.0)) * 0.08
            local roll = math.sin(ConceptLoop.time * 10.0) * 4.0
            StageScene.SetPropTransform("giant_monster", -13.40, bob, ConceptLoop.monster_z, 0.0, 0.0, roll, 1.0, 1.0, 1.0)
        end
        if px < -14.6 then
            StageScene.SetPropVisible("giant_monster", false)
            ConceptLoop.phase = "stairs"
            ConceptLoop.phase_t = 0.0
        end
    elseif ConceptLoop.phase == "stairs" then
        if px < m.exit_stairs[1] or py < m.exit_stairs[2] then
            ConceptLoop.phase = "title"
            ConceptLoop.phase_t = 0.0
            StageScene.PlayAudio("title_sting", nil, 0.95, false, "")
        end
    elseif ConceptLoop.phase == "title" then
        local tt = ConceptLoop.phase_t
        local alpha = clamp(tt / 1.2, 0.0, 1.0)
        if tt > 3.6 then
            alpha = clamp(1.0 - (tt - 3.6) / 0.8, 0.0, 1.0)
        end
        local ghost = lerp(26.0, 0.0, clamp(tt / 2.6, 0.0, 1.0))
        StageScene.SetTitleOverlay("S I L E N T   H I L L S", "", alpha, ghost)
        if tt >= 4.5 then
            StageScene.SetTitleOverlay("", "", 0.0, 0.0)
            ConceptLoop.phase = "done"
            StageScene.FinishLoop()
        end
    end
    if ConceptLoop.phase == "corridor" or ConceptLoop.phase == "toys" or
       ConceptLoop.phase == "ambush" or ConceptLoop.phase == "chase_toys" then
        Clockwork.return_light(dt, pz)
        local ticking = (pz > 12.4 and ConceptLoop.phase == "corridor") or
                         (ConceptLoop.phase == "toys" and (not ConceptLoop.shot1g_started or ConceptLoop.collapse_t < 1.0))
        Clockwork.tick(ConceptLoop.time, ticking, ConceptLoop.phase == "chase_toys")
    end
    M_K.chase_mix(dt)
    M_K.play_lens(window_light)
end
function ConceptLoop.ForceState(state, t)
    if state == "beat" then
        ConceptLoop.beat_hold = t and t > 0 and t or nil
        return
    end
    t = t or 0.0
    StageScene.SetAirDust(state == "open_frame")
    ConceptLoop.time = t
    if state == "live" then
        ConceptLoop.forced_hold = false
        return
    elseif state == "child_head_on" then
        ConceptLoop.SetChildHeadEnabled(true)
        return
    elseif state == "child_head_off" then
        ConceptLoop.SetChildHeadEnabled(false)
        return
    elseif state == "child_body_on" then
        ConceptLoop.SetChildBodyEnabled(true)
        return
    elseif state == "child_body_off" then
        ConceptLoop.SetChildBodyEnabled(false)
        return
    elseif state == "end_chase_caught" then
        on_chase_caught()
        return
    elseif state == "toys_live" then
        StageScene.SetCollisionOwnerActive("COL_SchoolThreshold", false)
        ConceptLoop.hall_cue = 1389
        ConceptLoop.arch_start = t
        Clockwork.set_power(1)
        ConceptLoop.forced_hold = false
        ConceptLoop.door2_locked = true
        ConceptLoop.phase = "corridor"
        ConceptLoop.swarm_time = 3.6
        ConceptLoop.phase_t = 9.8
        StageScene.SetTitleOverlay("", "", 0.0, 0.0)
        StageScene.WarpPlayer(0.02, 0.0, 16.50, 180.0, -6.0)
        return
    elseif state == "end_live" then
        ConceptLoop.forced_hold = false
        enter_end_set(true, false)
        return
    elseif state == "end_chase_live" then
        ConceptLoop.forced_hold = false
        enter_end_set(true, true)
        return
    elseif (state == "hsh_frame" and t >= 2600.0) or state == "hsh_far" then
        enter_end_set(false, false)
        StageScene.SetVolSmoke(0.0)
        ConceptLoop.forced_hold = true
        local fi = clamp(t >= 2600.0 and t or 2651.0, 2634.0, 2681.0)
        StageScene.SetPropTransform("Corridor_Door_WestOpen1", -0.980, 0.0, -8.00, 0.0, 2.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTransform("Corridor_Door_WestOpen2", -0.980, 0.0, -12.20, 0.0, 4.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTint("Corridor_Door_WestOpen1", 0.42, 0.40, 0.40, 1.0)
        StageScene.SetPropTint("Corridor_Door_WestOpen2", 0.42, 0.40, 0.40, 1.0)
        set_end_lamp_hidden("Lamp_Corridor_N1", true)
        set_end_lamp_hidden("Lamp_Corridor_M1", true)
        set_end_lamp_hidden("Lamp_Corridor_S2", true)
        set_end_lamp("Lamp_Corridor_S1", true, 3600.0, 1.00, 0.92, 0.78)
        StageScene.SetLight("L_end_lamp_S2", true, 9600.0, 0.84, 0.92, 1.00)
        StageScene.SetLight("L_end_lamp_M1", true, 10200.0, 0.84, 0.92, 1.00)
        StageScene.SetLight("L_end_lamp_N1", true, 9600.0, 0.84, 0.92, 1.00)
        StageScene.SetLightPos("L_end_south_fill", 0.00, 0.95, -5.20)
        StageScene.SetLight("L_end_south_fill", true, 3200.0, 1.00, 0.88, 0.68)
        StageScene.SetLightPos("L_end_fan_backlight", 0.12, 2.42, -4.55)
        StageScene.SetLightAim("L_end_fan_backlight", -0.06, -0.88, -0.46, 94.0, 52.0, 8.2)
        StageScene.SetLight("L_end_fan_backlight", true, 29500.0, 1.00, 0.90, 0.72)
        StageScene.SetLightPos("L_end_blood_key", 0.00, 1.65, -18.80)
        StageScene.SetLightAim("L_end_blood_key", 0.00, -0.18, 0.98, 172.0, 130.0, 18.0)
        StageScene.SetLight("L_end_blood_key", true, 26000.0, 0.86, 0.93, 1.00)
        show_hsh_action("hsh_far_crawl", HSH_FAR_CRAWL_ANCHOR[1], HSH_FAR_CRAWL_ANCHOR[2], HSH_FAR_CRAWL_ANCHOR[3], 180.0, fi, true)
        StageScene.SetPropTint("hsh_far_crawl", 2.15, 2.02, 1.88, 1.0)
        StageScene.SetPropVisible("end_fan_veil", false)
        StageScene.SetPropVisible("end_smoke_burst", false)
        StageScene.SetPropVisible("end_corner_fog", false)
        StageScene.SetPropVisible("ExhaustFan_HazeCard_Bar", false)
        StageScene.SetAtmosphere(0.011, 0.80, 0.86, 0.94, 3.5, 28.0, 0.022, 0.024, 0.028)
        StageScene.SetBloom(1.45, 1.20, 2.25)
        StageScene.SetDof(true, 10.5, 2.8, 30.0, false, 0.0)
        StageScene.SetLens(0.85, 0.24, 0.56)
        StageScene.SetFilmicGrade(0.88, 0.98, 0.34, 0.95, 0.90, 0.96, 1.04, 1.04, 1.00, 0.93, 0.024, 0.027, 0.032)
        StageScene.SetHaze(0.012, 0.52, 0.30, 16.0, 0.0, 0.82, 0.86, 0.92)
        StageScene.SetGiBoost(0.85)
        local w2651 = smoothstep((fi - 2642.0) / 8.0)
        StageScene.SetGrade(0.95, 0.99, 1.04, lerp(-0.04, -0.56, w2651), 0.80, 0.88, 0.024, 0.027, 0.032, 0.82, true)
        return
    elseif state == "hsh_end_chase_view" then
        enter_end_set(false, false)
        ConceptLoop.forced_hold = true
        local hz = (t ~= 0.0) and t or -4.8
        local lf = 1.0 + ((math.abs(hz) / HSH_STRIDE_M) * HSH_LOOP_FRAMES) % HSH_LOOP_FRAMES
        set_end_lamp("Lamp_Corridor_M1", false, 0.0, 0.82, 0.98, 0.91)
        set_end_lamp("Lamp_Corridor_N1", true, 2600.0, 0.80, 0.88, 0.94)
        set_end_lamp("Lamp_Corridor_S2", true, 4600.0, 0.86, 0.94, 0.92)
        set_end_lamp("Lamp_Corridor_S1", true, 5200.0, 0.92, 0.96, 0.90)
        StageScene.SetLight("L_end_south_fill", true, 5800.0, 0.90, 0.95, 0.92)
        show_hsh_end_chase(hz, lf)
        StageScene.SetPropTint("hsh_crawl_loop", 2.15, 2.25, 2.38, 1.0)
        StageScene.SetAtmosphere(0.032, 1.35, 1.75, 2.20, 1.5, 20.0, 0.038, 0.048, 0.062)
        StageScene.SetGrade(0.94, 1.00, 1.04, -2.85, 0.78, 0.88, 0.038, 0.048, 0.062, 0.65, true)
        return
    elseif state:sub(1, 4) == "end_" then
        enter_end_set(false, false)
        ConceptLoop.forced_hold = true
        if state == "end_start" then
            local frame_f = (t and t >= 2020.0) and t or 2060.0
            apply_end_smoke_frame(2150.0, false)
            if frame_f <= 2045.0 then
                set_end_lamp("Lamp_Corridor_S1", true, 3600.0, 0.94, 0.96, 0.94)
                StageScene.SetLight("L_end_south_fill", true, 3400.0, 0.94, 0.95, 0.92)
                StageScene.SetDof(true, 1.8, 1.8, 32.0, false, 0.0)
                StageScene.SetLens(0.95, 0.34, 0.03, 46.0, 9.0)
                StageScene.SetGrade(0.96, 0.99, 1.01, -2.52, 0.82, 0.88, 0.014, 0.018, 0.022, 0.78, true)
            elseif frame_f <= 2075.0 then
                set_end_lamp("Lamp_Corridor_S1", true, 320.0, 0.78, 0.92, 0.92)
                set_end_lamp("Lamp_Corridor_S2", true, 1000.0, 0.82, 0.94, 0.92)
                set_end_lamp("Lamp_Corridor_M1", true, 2800.0, 0.88, 0.96, 0.90)
                set_end_lamp("Lamp_Corridor_N1", true, 2200.0, 0.86, 0.94, 0.94)
                StageScene.SetLight("L_end_south_fill", true, 160.0, 0.72, 0.86, 0.92)
                StageScene.SetDof(true, 14.0, 1.8, 32.0, false, 0.0)
                StageScene.SetLens(0.90, 0.28, 0.36)
                StageScene.SetGrade(0.90, 0.98, 1.06, -3.65, 0.82, 0.88, 0.004, 0.006, 0.010, 0.78, true)
            else
                set_end_lamp("Lamp_Corridor_S1", false, 0.0, 0.80, 0.95, 0.90)
                set_end_lamp("Lamp_Corridor_S2", true, 10500.0, 0.94, 0.96, 0.88)
                set_end_lamp("Lamp_Corridor_M1", true, 11800.0, 0.96, 0.96, 0.86)
                set_end_lamp("Lamp_Corridor_N1", true, 8400.0, 0.90, 0.96, 0.92)
                StageScene.SetLightPos("L_end_south_fill", 0.00, 1.55, -8.50)
                StageScene.SetLight("L_end_south_fill", true, 3200.0, 0.94, 0.95, 0.88)
                StageScene.SetBloom(3.25, 1.45, 3.85)
                StageScene.SetDof(true, 11.0, 1.5, 34.0, false, 0.0)
                StageScene.SetLens(0.85, 0.26, 0.48)
                StageScene.SetGrade(0.96, 0.99, 1.02, -1.92, 0.82, 0.88, 0.018, 0.022, 0.026, 0.78, true)
            end
        elseif state == "end_lamp_off" then
            local frame_f = (t and t >= 2100.0) and t or 2160.0
            set_end_lamp("Lamp_Corridor_M1", false, 0.0, 0.82, 0.98, 0.91)
            set_end_lamp("Lamp_Corridor_N1", false, 0.0, 0.72, 0.86, 0.98)
            apply_end_smoke_frame(frame_f, false)
            if frame_f < 2195.0 then
                StageScene.SetLight("L_end_lamp_S2", false, 0.0, 0.76, 0.94, 0.90)
                StageScene.SetLightPos("L_end_south_fill", 0.08, 1.46, -15.70)
                StageScene.SetLight("L_end_south_fill", true, 5400.0, 0.88, 0.92, 0.94)
                StageScene.SetLight("L_end_blood_key", true, 4000.0, 0.62, 0.86, 1.00)
                StageScene.SetBloom(3.40, 1.45, 4.10)
                StageScene.SetDof(true, 11.0, 1.25, 36.0, false, 0.0)
                StageScene.SetLens(0.90, 0.30, 0.38)
                StageScene.SetMotionBlur(1.0 / 18.0)
                StageScene.SetGrade(0.92, 0.99, 1.05, -2.32, 0.82, 0.88, 0.016, 0.022, 0.030, 0.78, true)
            else
                StageScene.SetLight("L_end_lamp_S2", true, 520.0, 0.68, 0.86, 0.98)
                StageScene.SetLight("L_end_south_fill", false, 0.0, 0.76, 0.90, 0.88)
                StageScene.SetLight("L_end_fan_backlight", true, 4400.0, 0.30, 0.68, 1.00)
                StageScene.SetLight("L_end_blood_key", true, 2800.0, 0.44, 0.76, 1.00)
                StageScene.SetDof(true, 3.6, 2.2, 28.0, false, 0.0)
                StageScene.SetLens(0.95, 0.30, 0.56)
                StageScene.SetGrade(0.90, 0.98, 1.06, -2.68, 0.80, 0.88, 0.014, 0.020, 0.032, 0.78, true)
            end
        elseif state == "end_fly" then
            local frame_f = (t >= 2273.0 and t <= 2295.0) and t or 2276.0
            set_end_lamp("Lamp_Corridor_M1", false, 0.0, 0.82, 0.98, 0.91)
            set_end_lamp("Lamp_Corridor_N1", false, 0.0, 0.72, 0.86, 0.98)
            StageScene.SetLight("L_end_lamp_S2", true, 520.0, 0.70, 0.88, 0.96)
            StageScene.SetLight("L_end_south_fill", false, 0.0, 0.76, 0.90, 0.88)
            if frame_f <= 2278.0 then
                StageScene.SetPropVisible("FlyingDoor", true)
                StageScene.SetPropVisible("WallDoor", false)
                local fx, fy, fz, rx, ry, rz = sample_flying_door(frame_f)
                StageScene.SetPropTransform("FlyingDoor", fx, fy, fz, rx, ry, rz, 1.0, 1.0, 1.0)
            else
                StageScene.SetPropVisible("FlyingDoor", false)
                StageScene.SetPropVisible("WallDoor", true)
                StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            end
            apply_end_smoke_frame(frame_f, false)
            StageScene.SetLens(LOOK_END_CORRIDOR.ca, LOOK_END_CORRIDOR.vig, 0.52)
            StageScene.SetDof(true, 3.2, 2.2, 28.0, false, 0.0)
        elseif state == "end_stuck" then
            local frame_f = (t >= 2278.0 and t <= 2384.0) and t or 2300.0
            set_end_lamp("Lamp_Corridor_M1", false, 0.0, 0.82, 0.98, 0.91)
            set_end_lamp("Lamp_Corridor_N1", false, 0.0, 0.72, 0.86, 0.98)
            StageScene.SetLight("L_end_lamp_S2", true, 520.0, 0.70, 0.88, 0.96)
            StageScene.SetLight("L_end_south_fill", false, 0.0, 0.76, 0.90, 0.88)
            StageScene.SetPropVisible("FlyingDoor", false)
            StageScene.SetPropVisible("WallDoor", true)
            StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            apply_end_smoke_frame(frame_f, false)
            local soft_st = sample_curve({ {2300.0, 0.44}, {2360.0, 0.34}, {2384.0, 0.34} }, frame_f)
            StageScene.SetLens(LOOK_END_CORRIDOR.ca, LOOK_END_CORRIDOR.vig, soft_st)
            StageScene.SetDof(true, 2.8, 2.4, 28.0, false, 0.0)
        elseif state == "end_open" or state == "end_stairs" or state == "end_fade" then
            local raw_f = (t and t >= 2384.0) and t or 2418.0
            local frame_f = (state == "end_stairs" or state == "end_fade") and 2511.0 or clamp(raw_f, 2384.0, 2511.0)
            local ang = sample_wall_door_angle(frame_f)
            set_end_lamp("Lamp_Corridor_M1", false, 0.0, 0.82, 0.98, 0.91)
            set_end_lamp("Lamp_Corridor_N1", false, 0.0, 0.72, 0.86, 0.98)
            StageScene.SetLight("L_end_lamp_S2", true, 520.0, 0.70, 0.88, 0.96)
            StageScene.SetLight("L_end_south_fill", false, 0.0, 0.76, 0.90, 0.88)
            StageScene.SetPropTint("WallDoor", 1.85, 1.72, 1.54, 1.0)
            StageScene.SetPropVisible("FlyingDoor", false)
            StageScene.SetPropVisible("WallDoor", true)
            StageScene.SetPropTransform("WallDoor", 0.998, 0.0, -21.10, 0.0, -ang, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetPropVisible("Doorway_Broken", ang > 0.3)
            StageScene.SetCollisionOwnerActive("COL_WallDoor", ang < 35.0)
            if state == "end_stairs" or state == "end_fade" then
                apply_end_smoke_frame(2511.0, true)
                local st_f = (t and t >= 2680.0) and t or 2700.0
                local w2820 = smoothstep((st_f - 2785.0) / 30.0)
                local w2700 = 1.0 - smoothstep((st_f - 2715.0) / 35.0)
                if w2700 < 0.05 then
                    StageScene.SetPropTint("WallDoor", 3.10, 3.00, 2.85, 1.0)
                    StageScene.SetLight("L_end_lamp_S2", true, lerp(2300.0, 1950.0, w2820), 0.86, 0.88, 0.88)
                else
                    StageScene.SetPropTint("WallDoor", 2.85, 2.75, 2.60, 1.0)
                    StageScene.SetLight("L_end_lamp_S2", true, 1850.0, 0.82, 0.86, 0.90)
                end
                local bulb_lm = lerp(lerp(1750.0, 2500.0, w2700), 2100.0, w2820)
                local glow_lm = lerp(lerp(980.0, 1050.0, w2700), 740.0, w2820)
                local mid_lm  = lerp(lerp(120.0, 1200.0, w2700), 140.0, w2820)
                local deep_lm = lerp(lerp(50.0, 900.0, w2700), 60.0, w2820)
                StageScene.SetLight("L_end_stair_bulb", true, bulb_lm, 0.96, 0.94, 0.90)
                if w2700 < 0.05 then
                    StageScene.SetLightPos("L_end_stair_glow", 1.56, lerp(0.95, 1.22, w2820), -20.70)
                else
                    StageScene.SetLightPos("L_end_stair_glow", 1.85, 0.95, -20.70)
                end
                StageScene.SetLight("L_end_stair_glow", true, glow_lm, 0.95, 0.92, 0.86)
                StageScene.SetLight("L_end_stair_mid",  true, mid_lm,  0.95, 0.92, 0.87)
                StageScene.SetLight("L_end_stair_deep", true, deep_lm, 0.94, 0.90, 0.85)
                StageScene.SetLight("L_end_fan_backlight", true, lerp(lerp(620.0, 1050.0, w2700), 520.0, w2820), 0.42, 0.62, 0.90)
                if w2700 < 0.05 then
                    StageScene.SetLightPos("L_end_blood_key", 0.28, 0.98, -20.02)
                    StageScene.SetLightAim("L_end_blood_key", 0.85, -0.18, 0.50, 140.0, 88.0, 7.5)
                    StageScene.SetLight("L_end_blood_key", true, lerp(920.0, 780.0, w2820), 0.36, 0.56, 0.88)
                else
                    StageScene.SetLight("L_end_blood_key", true, 1450.0, 0.46, 0.68, 0.94)
                end
                ConceptLoop.fog = copy_fog(FOG_END_STAIRS)
                apply_fog(ConceptLoop.fog)
                StageScene.SetBloom(lerp(1.85, 1.35, w2700), 1.25, 2.25)
                ConceptLoop.look = copy_look(LOOK_END_STAIRS)
                apply_look(ConceptLoop.look, false)
                StageScene.SetLens(LOOK_END_STAIRS.ca, LOOK_END_STAIRS.vig, lerp(0.46, 0.48, w2700))
                StageScene.SetFilmicGrade(0.64, 0.94, 0.36, 0.90,
                                          0.95, 0.96, 0.97,
                                          1.00, 0.97, 0.93,
                                          lerp(lerp(0.018, 0.010, w2700), 0.024, w2820),
                                          lerp(lerp(0.018, 0.010, w2700), 0.023, w2820),
                                          lerp(lerp(0.018, 0.010, w2700), 0.022, w2820))
                local ev_st = lerp(lerp(-3.16, -3.72, w2700), -2.72, w2820)
                local amb_st = lerp(lerp(0.088, 0.058, w2700), 0.095, w2820)
                StageScene.SetGrade(0.96, 0.97, 0.98, ev_st, 0.84, 0.86, amb_st, amb_st * 0.97, amb_st * 0.94, 0.78, true)
                if state == "end_fade" or (t and t >= 2862.0) then
                    local desc_fi = clamp((t and t >= 2862.0) and t or 2950.0, 2861.0, 3020.0)
                    apply_end_descent_frame(desc_fi)
                end
            else
                local ef = clamp(raw_f, 2384.0, 2600.0)
                local s2_lm = sample_curve({{2400.0, 520.0}, {2418.0, 680.0}, {2470.0, 640.0}, {2511.0, 0.0}, {2560.0, 420.0}}, ef)
                StageScene.SetLight("L_end_lamp_S2", s2_lm > 1.0, s2_lm, 0.70, 0.88, 0.96)
                StageScene.SetPropTint("WallDoor", 1.85, 2.05, 2.25, 1.0)
                local sb_lm = sample_curve({{2400.0, 6200.0}, {2418.0, 8600.0}, {2470.0, 6600.0}, {2511.0, 5400.0}, {2560.0, 6800.0}}, ef)
                local sg_lm = sample_curve({{2400.0, 3600.0}, {2418.0, 5000.0}, {2470.0, 4000.0}, {2511.0, 2600.0}, {2560.0, 4200.0}}, ef)
                local sw_w  = smoothstep((ef - 2425.0) / 30.0)
                local sr, sg, sb = lerp(0.92, 1.00, sw_w), lerp(0.94, 0.86, sw_w), lerp(0.96, 0.68, sw_w)
                StageScene.SetLight("L_end_stair_bulb", true, sb_lm, sr, sg, sb)
                StageScene.SetLightPos("L_end_stair_glow", 1.42, 1.50, -20.82)
                StageScene.SetLight("L_end_stair_glow", true, sg_lm, sr, sg * 0.98, sb * 0.96)
                StageScene.SetLight("L_end_stair_mid",  true, 3400.0, sr, sg, sb)
                StageScene.SetLight("L_end_stair_deep", true, 2400.0, sr, sg, sb)
                apply_end_smoke_frame(ef, false)
                StageScene.SetDof(true, 2.4, 2.4, 28.0, false, 0.0)
            end
        elseif state == "end_title" then
            local fi = (t and t >= 3021.0) and t or 3150.0
            FadeFunction.SetFadeColor(0, 0, 0, 255)
            FadeFunction.CallFadeOut(0.0)
            if fi < 3208.0 then
                StageScene.SetTitleOverlay("S I L E N T   H I L L S", "", 1.0, 0.0, fi)
            else
                StageScene.SetTitleOverlay("", "", 0.0, 0.0, fi)
            end
        end
        return
    end
    if ConceptLoop.end_set_active then
        StageScene.ReloadMainScene()
        ConceptLoop.end_set_active = false
        ConceptLoop.hsh_main_loaded = false
        ConceptLoop.hsh_end_loaded = false
        ConceptLoop.shot1g_loaded = false
        ConceptLoop.fig1c_loaded = false
    end
    local m = ConceptLoop.markers
    ConceptLoop.forced_hold = true
    StageScene.SetCollisionOwnerActive("COL_SchoolThreshold", false)
    ConceptLoop.arch_start = nil
    Clockwork.set_power(1)
    StageScene.SetPropTint("toy_set_glow_static", 1, 1, 1, 1)
    StageScene.SetTitleOverlay("", "", 0.0, 0.0)
    StageScene.SetLook("concept", 1.0)
    StageScene.SetDofFocusTarget(false, 0.0, 0.0, 0.0)
    if ConceptLoop.child_body_enabled then
        ensure_child_body_loaded()
    end
    reset_default_props()
    reset_default_lights()
    apply_fog(FOG_SEG1)
    if state == "entry" then
        ConceptLoop.phase = "ball_loop"
        StageScene.SetPropTransform("purple_ball",  0.9293, 0.098, 6.0781, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTransform("green_ball",  -0.1445, 0.09375, 5.6219, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    elseif state == "open_frame" then
        ConceptLoop.phase = "ball_loop"
        local fi = clamp(math.floor(t + 0.5), 78, 740)
        local open_ev_curve = {
            { 78.0, -2.42}, {120.0, -4.45}, {150.0, -5.05}, {180.0, -4.95},
            {250.0, -5.35}, {260.0, -4.70}, {300.0, -1.15}, {320.0, -1.62}, {380.0, -2.85}, {440.0, -2.82},
            {560.0, -2.42}, {680.0, -2.88}, {705.0, -2.80}, {740.0, -2.72},
        }
        local ev_pin = sample_curve(open_ev_curve, fi)
        local open_deg = 0.0
        local bpos = { 0.9293, 0.098, 6.0781 }
        local ball_map = {
            [ 78] = { 0.0, { 0.6049, 0.098, 7.2114 } },
            [120] = { 0.0, { 0.5705, 0.098, 7.3854 } },
            [180] = { 0.0, { 0.6597, 0.098, 7.2978 } },
            [250] = { 0.0, { 0.6678, 0.098, 6.7621 } },
            [300] = { 0.0, { 0.8747, 0.098, 6.6073 } },
            [380] = { 0.0, { 1.0117, 0.098, 6.1345 } },
            [440] = { 0.0, { 0.6946, 0.098, 6.0805 } },
            [560] = { 0.0, { 0.9293, 0.098, 6.0781 } },
            [705] = {10.0, { 0.9550, 0.098, 6.0850 } },
            [740] = {34.0, { 1.3400, 0.098, 6.1400 } },
        }
        if ball_map[fi] then
            open_deg = ball_map[fi][1]
            bpos = ball_map[fi][2]
        end
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -open_deg, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTint("door2", 0.24, 0.34, 0.46, 1.0)
        StageScene.SetPropTint("pt_door2_frame", 0.56, 0.54, 0.52, 1.0)
        StageScene.SetPropVisible("purple_ball", true)
        StageScene.SetPropTransform("purple_ball", bpos[1], bpos[2], bpos[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        local show_gball = (fi >= 100.0 and fi <= 400.0)
        StageScene.SetPropVisible("green_ball", show_gball)
        if show_gball then
            StageScene.SetPropTransform("green_ball", -0.255, 0.066, 6.000, 0.0, 0.0, 0.0, 0.72, 0.72, 0.72)
            StageScene.SetPropTint("green_ball", 0.78, 0.92, 0.48, 1.0)
        end
        StageScene.SetPropVisible("open_set_far_wall", true)
        local w_win1 = 1.0 - smoothstep((fi - 365.0) / 40.0)
        StageScene.SetPropVisible("open_set_glow", true)
        StageScene.SetPropTint("open_set_glow", lerp(0.92, 1.00, w_win1), lerp(0.96, 1.00, w_win1), lerp(1.00, 1.00, w_win1), lerp(0.80, 1.00, w_win1))
        StageScene.SetPropVisible("open_set_haze", true)
        StageScene.SetPropTint("open_set_haze", 0.82, 0.89, 0.96, lerp(0.64, 0.36, w_win1))
        StageScene.SetPropVisible("open_set_door2_haze", true)
        StageScene.SetPropTint("open_set_door2_haze", 0.82, 0.88, 0.94, 0.62)
        if w_win1 > 0.01 then
            local key_lm = sample_curve({ {140.0, 2300.0}, {200.0, 1450.0}, {260.0, 1250.0}, {320.0, 1950.0}, {380.0, 2050.0}, {410.0, 7280.0} }, fi)
            StageScene.SetLight("Light_Window1_DaylightKey", true, lerp(7280.0, key_lm, w_win1),
                                lerp(0.69, 0.82, w_win1), lerp(0.89, 0.92, w_win1), lerp(1.00, 0.96, w_win1))
            local rwall_bounce = sample_curve({ {140.0, 420.0}, {200.0, 460.0}, {260.0, 380.0}, {320.0, 460.0}, {380.0, 520.0}, {410.0, 2080.0} }, fi)
            StageScene.SetLight("Light_Window1_FloorBounce", true, lerp(2080.0, rwall_bounce, w_win1), 0.68, 0.88, 1.00)
        else
            StageScene.SetLight("Light_Window1_DaylightKey", true, 7280.0, 0.69, 0.89, 1.00)
            StageScene.SetLight("Light_Window1_FloorBounce", true, 2080.0, 0.68, 0.88, 1.00)
        end
        local win1_bw = sample_curve({ {140.0, 1.28}, {200.0, 1.26}, {260.0, 1.22}, {320.0, 1.15}, {405.0, 1.58} }, fi)
        StageScene.SetBloom(win1_bw, lerp(1.08, 1.08, w_win1), lerp(2.45, 2.08, w_win1))
        ConceptLoop.look = copy_look(LOOK_SEG1)
        apply_look(ConceptLoop.look, false)
        if w_win1 > 0.01 then
            StageScene.SetFilmicGrade(LOOK_SEG1.sat, lerp(LOOK_SEG1.con, 0.96, w_win1), lerp(LOOK_SEG1.roll, 0.10, w_win1),
                                      LOOK_SEG1.gamma,
                                      LOOK_SEG1.sr, LOOK_SEG1.sg, LOOK_SEG1.sb,
                                      lerp(LOOK_SEG1.hr, 1.15, w_win1), lerp(LOOK_SEG1.hg, 1.15, w_win1), lerp(LOOK_SEG1.hb, 1.14, w_win1),
                                      LOOK_SEG1.lr, LOOK_SEG1.lg, LOOK_SEG1.lb)
        end
        local open_soft = sample_curve({ {140.0, 0.50}, {180.0, 0.37}, {320.0, 0.44}, {380.0, 0.48}, {420.0, 0.37}, {740.0, 0.37} }, fi)
        StageScene.SetLens(LOOK_SEG1.ca, lerp(LOOK_SEG1.vig, 0.06, w_win1), open_soft)
        local open_dof_f = sample_curve({
            {140.0, 4.2}, {300.0, 3.8}, {440.0, 3.1}, {560.0, 2.4}, {680.0, 1.9}, {740.0, 1.55},
        }, fi)
        local open_dof_ap = sample_curve({
            {140.0, 1.65}, {300.0, 1.80}, {440.0, 1.85}, {560.0, 1.90}, {680.0, 1.95}, {740.0, 2.05},
        }, fi)
        StageScene.SetDof(true, open_dof_f, open_dof_ap, 42.0, false, 0.0)
        apply_fog(FOG_SEG1)
        local open_haze_k = sample_curve({ {78.0, 1.73}, {120.0, 1.11}, {180.0, 0.61}, {250.0, 0.77}, {300.0, 0.22}, {380.0, 1.00} }, fi)
        StageScene.SetHaze(LOOK_SEG1.h_sc * open_haze_k, LOOK_SEG1.h_an, LOOK_SEG1.h_hf, LOOK_SEG1.h_md, LOOK_SEG1.h_by,
                           LOOK_SEG1.hr_c, LOOK_SEG1.hg_c, LOOK_SEG1.hb_c)
        local win1_ev_trim = sample_curve({ {140.0, 0.06}, {200.0, 0.16}, {260.0, 0.42}, {320.0, 0.08}, {380.0, 0.08}, {410.0, 0.00} }, fi)
        StageScene.SetGrade(0.98, 1.00, 1.02, ev_pin + win1_ev_trim, 0.54, 0.86, 0.010, 0.014, 0.018, 0.78, true)
    elseif state == "replay_1b" then
        ConceptLoop.phase = "ball_loop"
        StageScene.SetGrade(0.99, 1.02, 1.06, -6.28, 0.30, 0.90, 0.018, 0.022, 0.028, 1.25, true)
        ConceptLoop.p1b_track = ConceptLoop.p1b_track or read_track("phase1b_track.lua")
        local fi = clamp(math.floor(t + 0.5), 300, 776)
        local row = ConceptLoop.p1b_track and ConceptLoop.p1b_track[fi]
        local open_deg, bx, by, bz = 0.0, 0.96, 0.095, 5.98
        if row then
            open_deg, bx, by, bz = row[1], row[2], row[3], row[4]
        end
        local roll_deg = ((bx - 0.96) / 0.095) * (180.0 / math.pi)
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -open_deg, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTint("door2", 0.34, 0.44, 0.54, 1.0)
        StageScene.SetPropTransform("purple_ball", bx, by, bz, 0.0, 0.0, roll_deg, 1.0, 1.0, 1.0)
        StageScene.SetPropTransform("green_ball", -0.454, 0.080, 4.879, 0.0, 0.0, 0.0, 0.86, 0.86, 0.86)
        StageScene.SetLight("L_door2_room", false, 0.0, 1.0, 0.94, 0.84)
        StageScene.SetLight("L_seg1_bulb",  false, 0.0, 1.0, 0.96, 0.90)
        local d2_t = smoothstep((fi - 715.0) / 61.0)
        StageScene.SetLight("L_seg1_ambient", true, lerp(4800.0, 3800.0, smoothstep((fi - 400.0) / 220.0)), 0.70, 0.91, 0.95)
        StageScene.SetLight("L_door2_daylight", d2_t > 0.01, 2800.0 * d2_t, 0.78, 0.92, 0.98)
    elseif state == "replay_1c" then
        ConceptLoop.phase = "jumpscare"
        apply_phase1c_frame(t)
    elseif state == "fig1c" then
        ConceptLoop.phase = "jumpscare"
        ConceptLoop.SetChildHeadEnabled(true)
        apply_phase1c_frame(clamp(t, 740.0, 939.0))
        StageScene.SetBigZoom(true, ConceptLoop.p1c_zoom_target or 4.25)
    elseif state == "child_head" or state == "child_head_live" then
        ConceptLoop.phase = "jumpscare"
        ConceptLoop.SetChildHeadEnabled(true)
        ConceptLoop.door2_open_deg = 42.0
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -42.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropVisible("purple_ball", false)
        StageScene.SetPropVisible("green_ball", false)
        StageScene.SetPropVisible("p1c_figure_anim", false)
        place_child_head_in_gap(t, state == "child_head_live")
        StageScene.SetAtmosphere(0.003, 0.010, 0.012, 0.015, 2.5, 26.0, 0.005, 0.006, 0.008)
        StageScene.SetLight("L_door2_room",     true,  1450.0, 1.00, 0.98, 0.96)
        StageScene.SetLight("L_door2_front",    true,   480.0, 1.00, 0.96, 0.90)
        StageScene.SetLight("L_door2_daylight", false,    0.0, 0.84, 0.90, 0.92)
        StageScene.SetLight("L_door2_p1c_fill", true,  1250.0, 0.92, 0.95, 0.98)
        StageScene.SetLight("L_seg1_ambient",   true,  1300.0, 0.88, 0.92, 0.95)
        StageScene.SetLight("L_seg1_bulb",      false,    0.0, 1.00, 0.96, 0.90)
        StageScene.SetGrade(1.00, 1.01, 1.02, -5.60, 0.60, 0.94, 0.012, 0.013, 0.014, 0.45, true)
    elseif state == "child_body" then
        ConceptLoop.phase = "toys"
        ConceptLoop.SetChildBodyEnabled(true)
        apply_fog(FOG_SEG2)
        StageScene.SetPropVisible("kneeling_figure", false)
        StageScene.SetPropVisible("shadow_mass", false)
        StageScene.SetPropVisible("child_body", true)
        StageScene.SetPropTransform("child_body", m.kneel[1], m.kneel[2], m.kneel[3], 0.0, -90.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetLight("L_kneeling_rim", true, 520.0, 0.96, 0.94, 0.90)
    elseif string.sub(state, 1, 11) == "char_proof_" then
        ConceptLoop.phase = "jumpscare"
        disable_all_lights()
        StageScene.SetPropVisible("purple_ball", false)
        StageScene.SetPropVisible("green_ball", false)
        StageScene.SetPropVisible("p1c_figure_anim", false)
        StageScene.SetPropVisible("kneeling_figure", false)
        StageScene.SetPropVisible("shadow_mass", false)
        StageScene.SetPropVisible("toy_robot", false)
        StageScene.SetPropVisible("purple_mist", false)
        StageScene.SetPropVisible("head_jumpscare", false)
        StageScene.SetAtmosphere(0.0, 0.0, 0.0, 0.0, 20.0, 100.0, 0.0, 0.0, 0.0)
        StageScene.SetLens(0.0, 0.0, 0.0)
        StageScene.SetFilmicGrade(1.0, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0)
        StageScene.SetHaze(0.0, 0.5, 0.5, 10.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetDof(false, 2.0, 100.0, 35.0, false)
        StageScene.SetGrade(1.00, 1.00, 1.00, -4.22, 0.85, 0.95, 0.0025, 0.0025, 0.0025, 0.0, true)
        local is_before = (string.sub(state, -7) == "_before")
        local is_body = (string.find(state, "body", 1, true) ~= nil)
        local prop_id
        if is_body then
            if is_before then
                if not ConceptLoop.proof_body_before_loaded then
                    ConceptLoop.proof_body_before_loaded = StageScene.LoadProp("proof_body_before", "../../ref/concept/engine_chars/_before_body/prop.json")
                end
                prop_id = "proof_body_before"
            else
                ensure_child_body_loaded()
                prop_id = "child_body"
            end
            StageScene.SetPropTransform(prop_id, -0.30, 0.0, 9.50, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
            StageScene.SetPropVisible(prop_id, true)
            StageScene.SetLightPos("L_door2_p1c_fill", 0.08, 1.38, 8.20)
            StageScene.SetLightAim("L_door2_p1c_fill", -0.38, -0.86, 1.30, 72.0, 110.0, 6.0)
            StageScene.SetLight("L_door2_p1c_fill", true, 1050.0, 1.00, 0.93, 0.83)
        else
            if is_before then
                if not ConceptLoop.proof_head_before_loaded then
                    ConceptLoop.proof_head_before_loaded = StageScene.LoadProp("proof_head_before", "../../ref/concept/engine_chars/_before_head/prop.json")
                end
                prop_id = "proof_head_before"
            else
                ensure_child_head_loaded()
                prop_id = "child_head"
            end
            local is_q34 = (string.find(state, "q34", 1, true) ~= nil)
            local is_overhead = (string.find(state, "overhead", 1, true) ~= nil)
            if is_overhead then
                StageScene.SetPropTransform(prop_id, -0.30, 0.105, 9.50, -90.0, 0.0, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropAnimFrame(prop_id, 24.0)
                StageScene.SetLightPos("L_door2_p1c_fill", -0.14, 0.76, 9.76)
                StageScene.SetLightAim("L_door2_p1c_fill", -0.16, -0.62, -0.26, 70.0, 110.0, 1.6)
                StageScene.SetLight("L_door2_p1c_fill", true, 300.0, 1.00, 0.93, 0.83)
            elseif is_q34 then
                StageScene.SetPropTransform(prop_id, -0.30, 1.15, 9.50, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropAnimFrame(prop_id, 0.0)
                StageScene.SetLightPos("L_door2_p1c_fill", -0.48, 1.38, 10.02)
                StageScene.SetLightAim("L_door2_p1c_fill", 0.18, -0.23, -0.52, 70.0, 110.0, 1.05)
                StageScene.SetLight("L_door2_p1c_fill", true, 285.0, 1.00, 0.93, 0.83)
            else
                StageScene.SetPropTransform(prop_id, -0.30, 1.15, 9.50, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
                StageScene.SetPropAnimFrame(prop_id, 0.0)
                StageScene.SetLightPos("L_door2_p1c_fill", -0.12, 1.38, 10.12)
                StageScene.SetLightAim("L_door2_p1c_fill", -0.18, -0.23, -0.62, 70.0, 110.0, 1.15)
                StageScene.SetLight("L_door2_p1c_fill", true, 285.0, 1.00, 0.93, 0.83)
            end
            StageScene.SetPropVisible(prop_id, true)
            StageScene.SetPropAnimPlayback(prop_id, false, 1.0, true)
        end
    elseif state == "seg1_ball" or state == "ball_impact" then
        ConceptLoop.phase = "ball_loop"
        local bx = lerp(m.ball_contact[1], m.ball_origin[1], clamp(t / 1.5, 0.0, 1.0))
        StageScene.SetPropTransform("purple_ball", bx, 0.11, m.ball_origin[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    elseif state == "ball_inside" or (state == "jumpscare" and t < 0.83) then
        ConceptLoop.phase = "jumpscare"
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -68.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropTransform("purple_ball", m.ball_catch[1], 0.11, m.ball_catch[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetLight("L_door2_room", true, 1250.0, 1.00, 0.94, 0.84)
    elseif state == "head_jumpscare" or state == "jumpscare" then
        ConceptLoop.phase = "jumpscare"
        StageScene.SetPropVisible("purple_ball", false)
        StageScene.SetPropTransform("door2", m.door2[1], m.door2[2], m.door2[3], 0.0, -68.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetPropVisible("head_jumpscare", true)
        StageScene.SetPropTransform("head_jumpscare", m.head[1], m.head[2], m.head[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        StageScene.SetLight("L_door2_room", true, 260.0, 1.00, 0.94, 0.84)
        if t >= 3.0 then
            StageScene.SetPropVisible("mouth_tendril", true)
            StageScene.SetPropTransform("mouth_tendril", m.head[1], m.head[2] + 0.04, m.head[3], 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        end
    elseif state == "worms" then
        ConceptLoop.phase = "worms"
        set_far_corridor_hidden(false)
        StageScene.SetPropVisible("purple_ball", false)
        if not apply_swarm_frame(t or 1040.0, 0.0) then
            StageScene.SetPropVisible("wall_worms", true)
        end
    elseif state == "corridor_frame" or state == "corridor_swarms" or state == "seg1_swarm" or state == "swarm_frame" then
        ConceptLoop.phase = "corridor"
        set_far_corridor_hidden(false)
        StageScene.SetPropVisible("purple_ball", false)
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        StageScene.SetPropVisible("open_set_door2_haze", false)
        local fi = (t and t >= 935.0) and t or 1287.0
        if fi < 1095.0 then
            M_K.look_1d(fi)
            apply_swarm_frame(fi, 0.0)
        else
            StageScene.SetPropTint("door2", 0.42, 0.50, 0.58, 1.0)
            apply_corridor_1e_frame(fi)
        end
    elseif state == "toy_frame" or state == "shot_1g" then
        ConceptLoop.phase = "toys"
        set_far_corridor_hidden(false)
        StageScene.SetPropVisible("set_1e_toylamp_pink", false)
        StageScene.SetPropVisible("set_1e_toylamp_purple", false)
        StageScene.SetPropVisible("set_1e_pink_orb_halo", false)
        disable_all_lights()
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        StageScene.SetPropVisible("open_set_haze", false)
        StageScene.SetPropVisible("open_set_glow", false)
        StageScene.SetPropVisible("open_set_door2_haze", false)
        StageScene.SetPropVisible("wall_worms", false)
        StageScene.SetPropVisible("wall_swarms", false)
        hide_all_swarm()
        StageScene.SetPropVisible("giant_hand", false)
        StageScene.SetLook("concept", 1.0)
        local fi = clamp(t or 1797.0, 1440.0, 2030.0)
        if fi < 1650.0 then
            if ConceptLoop.shot1g_loaded then
                StageScene.SetPropVisible("child_kneel", false)
                StageScene.SetPropVisible("slug", false)
            end
            local is_entry = (fi <= 1560.0)
            local w1450 = 1.0 - smoothstep((fi - 1475.0) / 25.0)
            apply_toy_shot_lighting({ S03_1F = true, S03_1F_ENTRY = (w1450 > 0.01) })
            if w1450 > 0.01 then
                StageScene.SetLight("Light_Corridor_1E_CornerSpill", true, 320.0 * w1450, 0.62, 0.76, 0.92)
            end
            StageScene.SetLight("Light_Toy_1F_FarLeft",        true, 105.0, 0.46, 1.00, 0.56)
            StageScene.SetLight("Light_Toy_1F_Yellow",         true, 165.0, 1.00, 0.72, 0.22)
            StageScene.SetLight("Light_Toy_1F_Cyan",           true, 175.0, 0.24, 0.96, 0.86)
            StageScene.SetLight("Light_Toy_1F_UFO1",           true, 210.0, 0.86, 0.34, 1.00)
            StageScene.SetLight("Light_Toy_1F_Pink",           true, 155.0, 1.00, 0.24, 0.62)
            StageScene.SetLight("Light_Toy_1F_Robot1_Cyan",    true, 250.0, 0.20, 0.68, 1.00)
            StageScene.SetLight("Light_Toy_1F_Robot1_Magenta", true, 265.0, 0.96, 0.24, 1.00)
            if not is_entry then
                StageScene.SetPropTint("Toy_Robot_1F", 0.08, 0.10, 0.14, 1.0)
                StageScene.SetPropTint("toy_set_glow_1f1g", 0.58, 1.05, 1.85, 1.0)
                StageScene.SetLightPos("Light_Toy_1F_Cyan", -0.85, 0.14, 15.85)
                StageScene.SetLight("Light_Toy_1F_Cyan", true, 145.0, 0.18, 0.42, 1.00)
                StageScene.SetLightPos("Light_Toy_1F_Robot1_Cyan", -1.78, 0.22, 16.40)
                StageScene.SetLight("Light_Toy_1F_Robot1_Cyan", true, 420.0, 0.16, 0.74, 1.00)
                StageScene.SetLightPos("Light_Toy_1F_Robot1_Magenta", -1.92, 0.40, 16.56)
                StageScene.SetLight("Light_Toy_1F_Robot1_Magenta", true, 185.0, 0.84, 0.32, 1.00)
                StageScene.SetLight("Light_Toy_1F_UFO1", true, 245.0, 0.64, 0.96, 0.56)
                StageScene.SetLightPos("Light_Toy_1F_Pink", -1.92, 0.14, 16.12)
                StageScene.SetLight("Light_Toy_1F_Pink", true, 115.0, 0.30, 0.64, 1.00)
                StageScene.SetLight("Light_Corridor_1F_CoolBounce", true, 22.0, 0.46, 0.62, 0.86)
                StageScene.SetVolSmoke(1.70, -1.98, 0.34, 16.46, 1.55, 0.40, 1.10, 4.30, 0.0,
                                       0.64, 0.48, 1.00, 0.004, 3.60, 1.75, 0.0)
            else
                StageScene.SetLightPos("Light_Toy_1F_Cyan", 0.02, 0.11, 15.60)
                StageScene.SetLight("Light_Corridor_1F_CoolBounce", true, lerp(18.0, 155.0, w1450), 0.52, 0.66, 0.94)
            end
            update_toy_ufo_rings(fi, true)
            apply_fog(FOG_SEG2)
            apply_look(LOOK_SEG2, false)
        local soft_1g = sample_curve({
            {1650.0, 0.56}, {1700.0, 0.56}, {1760.0, 0.44}, {1797.0, 0.36}, {1824.0, 0.48}, {1860.0, 0.52},
        }, fi)
        StageScene.SetLens(LOOK_SEG2.ca, LOOK_SEG2.vig, soft_1g)
            if w1450 > 0.01 then
                StageScene.SetFilmicGrade(0.90, 0.98, 0.34, 0.92, 0.90, 0.94, 1.04, 1.04, 0.99, 0.94,
                                          0.012 * w1450 + 0.008 * (1.0 - w1450),
                                          0.014 * w1450 + 0.009 * (1.0 - w1450),
                                          0.018 * w1450 + 0.012 * (1.0 - w1450))
            end
            StageScene.SetLens(1.05, 0.34, 0.44)
            StageScene.SetDof(true, 3.0, 2.2, 30.0, false, 0.0)
            StageScene.SetBloom(3.45, 0.28, 4.35)
            local ev_1f = (is_entry and -0.58 or -0.02) + 0.58 * w1450
            local amb_1f = lerp(0.002, 0.010, w1450)
            StageScene.SetGrade(0.95, 0.96, 1.05, ev_1f, 0.56, 0.90, amb_1f, amb_1f * 1.1, amb_1f * 1.4 + 0.003, 0.76, true)
        elseif fi <= 1873.0 then
            apply_fog(FOG_SEG2)
            StageScene.SetBloom(0.75, 1.45, 1.55)
            apply_shot1g_frame(fi, true)
        elseif fi <= 1960.0 then
            if ConceptLoop.shot1g_loaded then
                StageScene.SetPropVisible("child_kneel", false)
                StageScene.SetPropVisible("slug", false)
            end
            local is_ceil = (fi >= 1915.0)
            apply_toy_shot_lighting({ S05_1H = true, S05_1H_FLASH = not is_ceil, S05_1H_CEILING = is_ceil })
            update_toy_ufo_rings(fi, true)
            apply_fog(FOG_SEG2)
            apply_look(is_ceil and LOOK_HSH_REACH or LOOK_HSH_LOOM, false)
            StageScene.SetBloom(0.85, 1.00, 1.50)
            StageScene.SetGrade(0.96, 0.98, 1.04, 0.80, 0.56, 0.90, 0.010, 0.012, 0.016, 0.80, true)
        else
            if ConceptLoop.shot1g_loaded then
                StageScene.SetPropVisible("child_kneel", false)
                StageScene.SetPropVisible("slug", false)
            end
            apply_toy_shot_lighting({ S06_1I = true })
            update_toy_ufo_rings(fi, true)
            apply_s06_1i_chase_look()
        end
    elseif state == "toys" or state == "seg2_toys" then
        ConceptLoop.phase = "toys"
        set_far_corridor_hidden(false)
        disable_all_lights()
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        apply_fog(FOG_SEG2)
        apply_shot1g_frame(1700.0, false)
    elseif state == "kneeling" or state == "seg2_collapse" then
        ConceptLoop.phase = "toys"
        set_far_corridor_hidden(false)
        apply_fog(FOG_SEG2)
        local fi = (t and t >= 1.5) and 1836.0 or 1797.0
        apply_shot1g_frame(fi, true)
    elseif state == "hsh_frame" or state == "hsh_toy_chase_view" then
        ConceptLoop.phase = "ambush"
        set_far_corridor_hidden(false)
        StageScene.SetPropVisible("set_1e_toylamp_pink", false)
        StageScene.SetPropVisible("set_1e_toylamp_purple", false)
        StageScene.SetPropVisible("set_1e_pink_orb_halo", false)
        disable_all_lights()
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        StageScene.SetPropVisible("open_set_haze", false)
        StageScene.SetPropVisible("open_set_glow", false)
        StageScene.SetPropVisible("open_set_door2_haze", false)
        StageScene.SetPropVisible("wall_worms", false)
        StageScene.SetPropVisible("wall_swarms", false)
        StageScene.SetPropVisible("giant_hand", false)
        StageScene.SetPropVisible("giant_monster", false)
        StageScene.SetLook("concept", 1.0)
        if state == "hsh_toy_chase_view" then
            if ConceptLoop.shot1g_loaded then
                StageScene.SetPropVisible("child_kneel", false)
                StageScene.SetPropVisible("slug", false)
            end
            local hx = (t ~= 0.0) and t or -3.4
            local lf = 1.0 + ((math.abs(hx + 7.6) / HSH_STRIDE_M) * HSH_LOOP_FRAMES) % HSH_LOOP_FRAMES
            apply_toy_shot_lighting({ S06_1I = true })
            update_toy_ufo_rings(1985.0, true)
            apply_s06_1i_chase_look()
            show_hsh_action("hsh_crawl_loop", hx, 0.0, 16.5357, 90.0, lf, false)
            StageScene.SetPropTint("hsh_crawl_loop", 1.18, 0.98, 0.80, 1.0)
        else
            local fi = clamp(t or 1884.0, 1874.0, 2022.0)
            if fi <= 1886.5 then
                apply_shot1g_frame(1836.0, false)
                StageScene.SetPropVisible("slug", false)
                StageScene.SetLight("Light_1G_WarmFlash_Spot", false, 0.0, 1.00, 0.78, 0.48)
                StageScene.SetLight("L_1g_slug_olive", false, 0.0, 0.28, 0.56, 0.18)
                update_toy_ufo_rings(fi, true)
                local fl = sample_curve({
                    {1874.0, 0.45}, {1876.0, 1.00}, {1878.5, 0.16}, {1880.0, 0.00}, {1881.5, 0.04}, {1884.0, 0.54}, {1886.0, 0.25},
                }, fi)
                apply_fog(FOG_SEG2)
                apply_look(LOOK_HSH_LOOM, false)
                if fl < 0.04 then
                    disable_toy_set_lights()
                    StageScene.SetVolSmoke(0.0)
                    StageScene.SetLight("Light_Corridor_1G_LeftWallFill", true, 980.0, 0.54, 0.72, 0.94)
                    StageScene.SetLight("Light_Corridor_1G_FloorAmbient", true, 180.0, 0.52, 0.62, 0.88)
                    StageScene.SetLight("Light_Toy_1G_Violet", true, 110.0, 0.55, 0.24, 1.00)
                    StageScene.SetPropVisible("toy_set_haze_purple", false)
                    StageScene.SetLight("Light_1H_DoorwayFlash", false, 0.0, 1.00, 0.90, 0.72)
                    StageScene.SetLight("L_ambush_flash", false, 0.0, 1.00, 0.86, 0.68)
                    StageScene.SetFilmicGrade(0.90, 0.96, 0.36, 0.90, 0.86, 0.96, 1.04, 1.00, 0.97, 0.92, 0.022, 0.026, 0.032)
                    StageScene.SetLens(LOOK_HSH_LOOM.ca, LOOK_HSH_LOOM.vig, 0.62)
                    StageScene.SetBloom(0.75, 1.15, 1.55)
                    StageScene.SetGrade(0.94, 0.98, 1.04, 0.42, 0.56, 0.90, 0.018, 0.022, 0.028, 0.82, true)
                else
                    apply_toy_shot_lighting({ S05_1H = true, S05_1H_FLASH = true })
                    StageScene.SetLight("Light_1H_DoorwayFlash", true, fl * 1350.0, 1.00, 0.90, 0.72)
                    StageScene.SetLightPos("L_ambush_flash", -6.35, 1.65, 16.52)
                    StageScene.SetLight("L_ambush_flash", true, fl * 920.0, 1.00, 0.86, 0.68)
                    StageScene.SetBloom(0.90, 0.95, 1.55)
                    StageScene.SetGrade(0.96, 0.98, 1.04, lerp(-0.45, 0.15, fl), 0.56, 0.90, 0.005, 0.007, 0.009, 0.82, true)
                end
                show_hsh_loom(fi)
            elseif fi < 1919.0 then
                if ConceptLoop.shot1g_loaded then
                    StageScene.SetPropVisible("child_kneel", false)
                    StageScene.SetPropVisible("slug", false)
                end
                hide_all_hsh()
                disable_toy_set_lights()
                update_toy_ufo_rings(fi, true)
                StageScene.SetLight("Light_Corridor_1G_LeftWallFill", true, 560.0, 0.52, 0.68, 0.94)
                StageScene.SetLight("Light_Corridor_1G_FloorAmbient", true, 160.0, 0.58, 0.44, 0.96)
                StageScene.SetLight("Light_Toy_1G_Violet", true, 1350.0, 0.64, 0.34, 1.00)
                StageScene.SetLight("Light_Toy_1G_UFO2",   true, 1050.0, 0.58, 0.30, 1.00)
                StageScene.SetPropVisible("toy_set_haze_purple", true)
                StageScene.SetPropTint("toy_set_haze_purple", 0.88, 0.48, 1.00, 0.92)
                StageScene.SetVolSmoke(1.45, -6.20, 0.25, 16.35, 3.40, 0.58, 1.85, 1.85, 0.0,
                                       0.62, 0.46, 0.96, 0.036, 1.50, 1.15, fi * 0.04)
                apply_fog(FOG_SEG2)
                apply_look(LOOK_HSH_LOOM, false)
                StageScene.SetFilmicGrade(0.90, 0.96, 0.36, 0.90, 0.88, 0.94, 1.06, 1.00, 0.97, 0.94, 0.016, 0.018, 0.025)
                StageScene.SetLens(1.15, 0.45, 0.56)
                StageScene.SetBloom(1.85, 0.58, 2.50)
                StageScene.SetGrade(0.94, 0.94, 1.06, 0.02, 0.56, 0.90, 0.012, 0.013, 0.021, 0.86, true)
            elseif fi <= 1947.0 then
                if ConceptLoop.shot1g_loaded then
                    StageScene.SetPropVisible("child_kneel", false)
                    StageScene.SetPropVisible("slug", false)
                end
                apply_toy_shot_lighting({ S05_1H = true, S05_1H_CEILING = true })
                StageScene.SetLight("Light_Corridor_1G_LeftWallFill", false, 0.0, 0.54, 0.68, 0.94)
                update_toy_ufo_rings(fi, true)
                StageScene.SetLightAim("Light_1H_CeilingAmbient", 0.0, -1.0, 0.0, 168.0, 120.0, 8.5)
                StageScene.SetLight("Light_1H_CeilingAmbient", true, 2280.0, 0.58, 0.84, 0.96)
                StageScene.SetLightPos("L_ambush_flash", HSH_HAND_REACH_ANCHOR[1] - 0.05, 1.55, 16.05)
                StageScene.SetLightAim("L_ambush_flash", 0.0, -1.0, 0.0, 0.0, 0.0, 9.0)
                StageScene.SetLight("L_ambush_flash", true, 840.0, 1.00, 0.86, 0.64)
                apply_fog(FOG_SEG2)
                apply_look(LOOK_HSH_REACH, false)
                StageScene.SetBloom(1.30, 0.88, 1.90)
                StageScene.SetGrade(0.96, 0.98, 1.01, 1.44, 0.56, 0.90, 0.011, 0.013, 0.015, 0.85, true)
                show_hsh_action("hsh_hand_reach", HSH_HAND_REACH_ANCHOR[1], HSH_HAND_REACH_ANCHOR[2], HSH_HAND_REACH_ANCHOR[3], 90.0, clamp(fi, 1919.0, 1947.0), false)
                local rg = hsh_reach_gain(fi)
                StageScene.SetPropTint("hsh_hand_reach", 1.10 * rg, 1.06 * rg, 0.94 * rg, 1.0)
                if fi > 1939.0 then
                    StageScene.SetLightPos("L_ambush_flash", HSH_HAND_REACH_ANCHOR[1] - 0.55, 0.95, 16.30)
                    StageScene.SetLight("L_ambush_flash", true, 700.0, 1.00, 0.90, 0.72)
                else
                    StageScene.SetLight("L_ambush_flash", true, 3000.0 * rg, 1.00, 0.86, 0.64)
                end
                StageScene.SetLight("Light_1H_CeilingAmbient", true, 1500.0 * (0.25 + 0.75 * math.max(rg, smoothstep((fi - 1926.0) / 4.0))), 0.58, 0.84, 0.96)
            else
                if ConceptLoop.shot1g_loaded then
                    StageScene.SetPropVisible("child_kneel", false)
                    StageScene.SetPropVisible("slug", false)
                end
                apply_toy_shot_lighting({ S06_1I = true })
                update_toy_ufo_rings(fi, true)
                apply_s06_1i_chase_look(fi)
                show_hsh_crawl_chase(fi)
            end
        end
    elseif state == "giant_hand" or state == "seg2_ambush" then
        ConceptLoop.phase = "ambush"
        disable_all_lights()
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        apply_fog(FOG_SEG2)
        StageScene.SetPropVisible("giant_hand", false)
        apply_toy_shot_lighting({ S05_1H = true, S05_1H_CEILING = true })
        StageScene.SetLight("Light_Corridor_1G_LeftWallFill", false, 0.0, 0.54, 0.68, 0.94)
        StageScene.SetLightPos("L_ambush_flash", HSH_HAND_REACH_ANCHOR[1] - 0.55, 1.10, 16.25)
        StageScene.SetLightAim("L_ambush_flash", 0.0, -1.0, 0.0, 0.0, 0.0, 9.0)
        StageScene.SetLight("L_ambush_flash", true, 780.0, 1.00, 0.88, 0.72)
        show_hsh_action("hsh_hand_reach", HSH_HAND_REACH_ANCHOR[1], HSH_HAND_REACH_ANCHOR[2], HSH_HAND_REACH_ANCHOR[3], 90.0, 1938.0, false)
    elseif state == "blood_fans" or state == "seg3_sprint" then
        ConceptLoop.phase = "sprint"
        apply_fog(FOG_SEG3)
    elseif state == "stairs_door" or state == "seg3_door_open" then
        ConceptLoop.phase = "sprint"
        apply_fog(FOG_SEG3)
        StageScene.SetPropTransform("basement_door", m.bdoor[1], m.bdoor[2], m.bdoor[3], 0.0, -82.0, 0.0, 1.0, 1.0, 1.0)
    elseif state == "monster_rush" or state == "seg3_monster" then
        ConceptLoop.phase = "chase_toys"
        disable_all_lights()
        StageScene.SetPropVisible("open_set_far_wall", false)
        StageScene.SetCollisionOwnerActive("COL_OpenSet_FarWall", false)
        StageScene.SetPropVisible("giant_monster", false)
        apply_toy_shot_lighting({ S06_1I = true })
        show_hsh_action("hsh_crawl_loop", -2.8, 0.0, 16.5357, 90.0, 24.0, false)
    elseif state == "stairs" or state == "seg4_stairs" then
        ConceptLoop.phase = "stairs"
        apply_fog(FOG_STAIRS)
        StageScene.SetPropTransform("basement_door", m.bdoor[1], m.bdoor[2], m.bdoor[3], 0.0, -82.0, 0.0, 1.0, 1.0, 1.0)
    elseif state == "end_title" or state == "title" or state == "seg4_title" then
        ConceptLoop.phase = "title"
        local fi = (t and t >= 3021.0) and t or 3150.0
        FadeFunction.SetFadeColor(0, 0, 0, 255)
        FadeFunction.CallFadeOut(0.0)
        if fi < 3208.0 then
            StageScene.SetTitleOverlay("S I L E N T   H I L L S", "", 1.0, 0.0, fi)
        else
            StageScene.SetTitleOverlay("", "", 0.0, 0.0, fi)
        end
    end
end
