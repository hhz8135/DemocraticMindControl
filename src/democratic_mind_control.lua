-- HD2-Addon: mods/local/democratic_mind_control

local ffi = require('ffi')
local band = require('bit').band
local singleton = '__DemocraticMindControlVisualsV1'
if rawget(_G, singleton) then return end

ffi.cdef[[
void *GetModuleHandleA(const char *name);
void *GetProcAddress(void *module, const char *name);
typedef struct {
    uint32_t entity, reserved;
    uint64_t resource;
    float position[3];
    uint32_t reserved2;
} DmcVisualMarkerV1;
typedef struct {
    uint32_t serial;
    float position[3];
} DmcVisualPulseV1;
typedef struct {
    uint32_t epoch, flags, marker_count, pulse_count;
    DmcVisualMarkerV1 markers[48];
    DmcVisualPulseV1 pulses[32];
} DmcVisualFrameV1;
]]

local dll = ffi.C.GetModuleHandleA('democratic_mind_control.dll')
if dll == nil then return end
local frame_address = ffi.C.GetProcAddress(dll, 'democratic_mind_control_frame_v1')
local ack_address = ffi.C.GetProcAddress(dll, 'democratic_mind_control_visual_ack_v1')
if frame_address == nil or ack_address == nil then return end

local read_frame = ffi.cast('int (*)(DmcVisualFrameV1 *, uint32_t)', frame_address)
local acknowledge = ffi.cast('void (*)(uint32_t, uint32_t)', ack_address)
local buffer = ffi.new('DmcVisualFrameV1[1]')
local frame_size = ffi.sizeof(buffer)

local PULSE_RESOURCE = 'cb933d06c9985a06'
local AURA_RESOURCE = '57ab76de596a437d'
local DISPLAY_RANGE_SQUARED = 50 * 50
local DEFAULT_HEAD_HEIGHT = 2.6
local HEAD_HEIGHTS = {
    {0x8ff0a839830a7692ULL, 0.9}, -- Scavenger
    {0x51eea86bf6997e4eULL, 0.9}, -- Scavenger (tier 1)
    {0xd9511e9f6bd62e3fULL, 1.4}, -- Hunter
    {0xeacee39fa017b495ULL, 1.8}, -- Warrior
    {0x1a7fcdff98c664b0ULL, 3.4}, -- Charger
    {0x9e2e17f2ccccafddULL, 9.0}, -- Bile Titan
    {0x7ece5304f868f6b3ULL, 1.9}, -- Trooper
    {0xae63e525853d7044ULL, 2.6}, -- Devastator
    {0x137988cea16458f7ULL, 3.7}, -- Hulk Bruiser
    {0xf8131632aa867107ULL, 3.7}, -- Scout Strider
    {0xfb9937035d652c43ULL, 1.7}, -- Scout Strider rider (seat-relative root)
    {0x78e1497571012c47ULL, 1.9}, -- Voteless
    {0xda40bb347c7447f2ULL, 2.8}, -- Overseer
    {0x965eae5a51acdd4aULL, 6.8}, -- Harvester
}

local function height(resource)
    -- LuaJIT compares the full uint64_t value; IDs must never pass through a Lua number.
    for _, preset in ipairs(HEAD_HEIGHTS) do
        if preset[1] == resource then return preset[2] end
    end
    return DEFAULT_HEAD_HEIGHT
end

local function finite(value)
    return type(value) == 'number' and value == value and math.abs(value) < math.huge
end

local function valid_position(x, y, z)
    return finite(x) and finite(y) and finite(z)
end

local function contains(worlds, target)
    if not worlds or target == nil then return false end
    for _, world in ipairs(worlds) do
        if world == target then return true end
    end
    return false
end

local function particle_handle(id)
    return type(id) == 'number' and id >= 0 and id < 0xffffffff and id % 1 == 0
end

local function play_particle(sr, world, resource, position)
    local function create()
        -- The installed binding can crash on a numeric fifth argument. Always pass exactly three.
        return sr.World.create_particles(world, sr.IdString64.from_hex(resource), position)
    end
    local ok, id = pcall(create)
    if ok and particle_handle(id) then return id end
end

local world, superseded_world, gui_world, gui
local epoch, consumed_serial = nil, 0
local aura, pulses, triangles = {}, {}, {}
local warned = false

local function playing(api, owner, id)
    local ok, active = pcall(api.are_particles_playing, owner, id)
    return ok and active == true
end

local function remove_particle(api, owner, id)
    if id == nil or not playing(api, owner, id) then return end
    if not pcall(api.destroy_particles, owner, id) then
        pcall(api.stop_spawning_particles, owner, id)
    end
end

local function clear_particles(api, worlds)
    if api and contains(worlds, world) then
        for _, effect in pairs(aura) do remove_particle(api, world, effect.id) end
        for _, pulse in ipairs(pulses) do remove_particle(api, world, pulse.id) end
    end
    aura, pulses = {}, {}
end

local function clear_gui(api, worlds)
    if gui and api and contains(worlds, gui_world) then
        pcall(api.destroy_gui, gui_world, gui)
    end
    gui, gui_world, triangles = nil, nil, {}
end

local function camera_pose(sr, owner)
    local V3, Matrix = sr.Vector3, sr.Matrix4x4
    if not V3 or not Matrix or not sr.World.debug_camera_pose then return end
    local pose = sr.World.debug_camera_pose(owner)
    if pose == nil then return end
    local origin = Matrix.translation(pose)
    if origin == nil then return end
    local x, y, z = V3.x(origin), V3.y(origin), V3.z(origin)
    if not valid_position(x, y, z) then return end
    return x, y, z, Matrix.forward(pose)
end

local function update_camera(sr, owner)
    local ok, x, y, z, forward = pcall(camera_pose, sr, owner)
    if ok then return x, y, z, forward end
end

local function particle_api(sr)
    local api = sr and sr.World
    return api and sr.IdString64 and sr.Vector3 and
           type(sr.IdString64.from_hex) == 'function' and type(api.create_particles) == 'function' and
           type(api.move_particles) == 'function' and type(api.are_particles_playing) == 'function' and
           type(api.destroy_particles) == 'function' and type(api.stop_spawning_particles) == 'function'
end

local function update_pulses(sr, frame, ready, dt)
    if not ready then return end
    local count = math.min(frame.pulse_count, 32)
    if count == 0 and #pulses == 0 then return end
    for i = #pulses, 1, -1 do
        local pulse = pulses[i]
        pulse.age = pulse.age + dt
        if pulse.age >= 2 and not playing(sr.World, world, pulse.id) then
            table.remove(pulses, i)
        end
    end
    for i = 0, count - 1 do
        local pulse = frame.pulses[i]
        if pulse.serial > consumed_serial then
            consumed_serial = pulse.serial
            local at = pulse.position
            if #pulses < 32 and valid_position(at[0], at[1], at[2]) then
                local id = play_particle(sr, world, PULSE_RESOURCE, sr.Vector3(at[0], at[1], at[2]))
                if id then pulses[#pulses + 1] = {id = id, age = 0} end
            end
        end
    end
end

local function update_aura(sr, positions, ready, dt)
    local api = sr.World
    for entity, effect in pairs(aura) do
        if not ready or positions[entity] == nil then
            remove_particle(api, world, effect.id)
            aura[entity] = nil
        end
    end
    if not ready then return end

    for entity, point in pairs(positions) do
        local effect = aura[entity]
        if effect then
            effect.retry = effect.retry - dt
            if effect.id and not playing(api, world, effect.id) then
                effect.id = nil
            end
            if not effect.id and effect.retry <= 0 then
                aura[entity], effect = nil, nil
            end
        end
        if effect and effect.id then
            local ok = pcall(api.move_particles, world, effect.id, point)
            if not ok then
                remove_particle(api, world, effect.id)
                effect.id = nil
                effect.retry = 1
            end
        elseif not effect then
            local id = play_particle(sr, world, AURA_RESOURCE, point)
            aura[entity] = {id = id, retry = 1}
        end
    end
end

local function draw_markers(sr, overlay, positions, forward, ox, oy, oz)
    local World, V3, Gui, Camera, Unit = sr.World, sr.Vector3, sr.Gui, sr.Camera, sr.Unit
    local drawn = 0
    if overlay and forward and next(positions) and Gui and Camera and Unit and sr.Color and
       Gui.triangle and Gui.destroy_triangle and Gui.resolution and World.create_screen_gui and World.destroy_gui then
        local cameras = World.units_by_resource(world, 'core/units/camera')
        local camera = type(cameras) == 'table' and cameras[1] and Unit.camera(cameras[1], 1)
        if camera then
            local sw, sh = Gui.resolution()
            assert(finite(sw) and finite(sh) and sw > 0 and sh > 0, 'invalid GUI resolution')
            local scale = math.min(sw / 1920, sh / 1080)
            local half, rise = 4 * scale, 7 * scale
            local color = sr.Color(255, 56, 200, 255)
            local fx, fy, fz = V3.x(forward), V3.y(forward), V3.z(forward)
            for _, point in pairs(positions) do
                local depth = (V3.x(point) - ox) * fx + (V3.y(point) - oy) * fy + (V3.z(point) - oz) * fz
                if depth > 0.5 then
                    local screen = Camera.world_to_screen(camera, point)
                    local x, y = V3.x(screen), V3.y(screen)
                    if x >= half and x <= sw - half and y >= 0 and y <= sh - rise then
                        if not gui then
                            gui = assert(World.create_screen_gui(overlay, 'scale', 1, 1))
                            gui_world = overlay
                        end
                        local a, b, tip = V3(x - half, 0, y + rise), V3(x + half, 0, y + rise), V3(x, 0, y)
                        drawn = drawn + 1
                        local id = triangles[drawn]
                        if id and Gui.update_triangle then
                            Gui.update_triangle(gui, id, a, b, tip, 951, color)
                        else
                            if id then Gui.destroy_triangle(gui, id) end
                            triangles[drawn] = assert(Gui.triangle(gui, a, b, tip, 951, color))
                        end
                    end
                end
            end
        end
    end
    for i = #triangles, drawn + 1, -1 do
        Gui.destroy_triangle(gui, triangles[i])
        triangles[i] = nil
    end
end

local function read_worlds(sr)
    if not sr or not sr.World or not sr.Application then return end
    local ok, worlds = pcall(sr.Application.worlds)
    if ok and type(worlds) == 'table' then return worlds end
end

local function discard_pulses(frame)
    for i = 0, math.min(frame.pulse_count, 32) - 1 do
        consumed_serial = math.max(consumed_serial, frame.pulses[i].serial)
    end
end

local function on_update(dt)
    if read_frame(buffer, frame_size) ~= 1 then return end
    local sr = rawget(_G, 'stingray')
    local frame = buffer[0]
    local active = band(frame.flags, 1) ~= 0
    if not active and not world and not gui then
        if epoch ~= frame.epoch then consumed_serial = 0 end
        epoch = frame.epoch
        discard_pulses(frame)
        acknowledge(epoch, consumed_serial)
        return
    end
    local worlds = read_worlds(sr)
    -- Defer native package release until the world list tells us whether we
    -- can still address the old world or whether the engine already retired it.
    if not worlds then return end
    local api = sr and sr.World
    local main
    if active and api then
        local ok, candidate = pcall(sr.Application.main_world)
        if ok and contains(worlds, candidate) then main = candidate end
    end

    local previous_world = world
    local epoch_changed = epoch ~= frame.epoch
    local world_changed = not epoch_changed and previous_world and previous_world ~= main
    if not active or epoch_changed or world ~= main then
        clear_particles(api, worlds)
        clear_gui(api, worlds)
        if epoch_changed then consumed_serial = 0 end
        if not active or world_changed then
            discard_pulses(frame)
        end
        epoch = frame.epoch
        if previous_world and previous_world ~= main then superseded_world = previous_world end
        if not contains(worlds, superseded_world) then superseded_world = nil end
        world = main
    end
    if not world or world_changed then
        acknowledge(epoch, consumed_serial)
        return
    end

    local elapsed = finite(dt) and math.max(0, dt) or 0
    local can_play = particle_api(sr) and band(frame.flags, 2) ~= 0
    if not can_play and (next(aura) or #pulses > 0) then clear_particles(api, worlds) end
    local ox, oy, oz, forward = update_camera(sr, world)
    local positions = {}
    if ox then
        for i = 0, math.min(frame.marker_count, 48) - 1 do
            local marker = frame.markers[i]
            local x, y, z = marker.position[0], marker.position[1], marker.position[2]
            if marker.entity ~= 0 and valid_position(x, y, z) then
                local dx, dy, dz = x - ox, y - oy, z - oz
                if dx * dx + dy * dy + dz * dz <= DISPLAY_RANGE_SQUARED then
                    positions[marker.entity] = sr.Vector3(x, y, z + height(marker.resource))
                end
            end
        end
    end

    update_aura(sr, positions, can_play, elapsed)
    update_pulses(sr, frame, can_play, elapsed)
    acknowledge(frame.epoch, consumed_serial)

    local overlay
    for _, candidate in ipairs(worlds) do
        if candidate ~= world and candidate ~= superseded_world then overlay = candidate break end
    end
    if gui and gui_world ~= overlay then clear_gui(api, worlds) end
    if not pcall(draw_markers, sr, overlay, positions, forward, ox, oy, oz) then
        clear_gui(api, worlds)
    end
end

local previous_update = rawget(_G, 'update')
rawset(_G, singleton, true)
_G.update = function(...)
    local ok, reason = pcall(on_update, ...)
    if not ok and not warned then
        warned = true
        print('[DemocraticMindControl] visual update: ' .. tostring(reason))
    end
    if previous_update then return previous_update(...) end
end
