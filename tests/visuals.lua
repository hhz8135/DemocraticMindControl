assert(jit and jit.version:match('^LuaJIT'), 'the game LuaJIT is required')

local ffi = require('ffi')
local addon = assert(DMC_ADDON_SOURCE, 'addon bytes from the build runner are required')
local pulse_hash, aura_hash = 'cb933d06c9985a06', '57ab76de596a437d'
local world_a, world_b, world_c, overlay = {}, {}, {}, {}
local world, worlds = world_a, {world_a, overlay}
local origin, direction = {0, 0, 0}, {0, 1, 0}
local world_reads, previous_updates = 0, 0
local bad_world_calls, invalid_handle_calls = 0, 0
local created, destroyed, stopped, moved, effects = {}, {}, {}, {}, {}
local next_effect, next_triangle = 0, 0
local fail_destroy, gui, fail_worlds
local vectors = setmetatable({}, {__mode = 'k'})
local hashes = setmetatable({}, {__mode = 'k'})
local function vector(x, y, z)
    assert(type(x) == 'number' and type(y) == 'number' and type(z) == 'number', 'Vector3 needs three numbers')
    local value = newproxy()
    vectors[value] = {x, y, z}
    return value
end
local function xyz(value)
    assert(type(value) == 'userdata' and vectors[value], 'expected a Vector3 userdata')
    return vectors[value]
end
local V3 = setmetatable({
    x = function(v) return xyz(v)[1] end,
    y = function(v) return xyz(v)[2] end,
    z = function(v) return xyz(v)[3] end,
}, {__call = function(_, ...) return vector(...) end})
local function live(candidate)
    for _, w in ipairs(worlds) do
        if w == candidate then return true end
    end
    return false
end
local function require_world(owner)
    if not live(owner) then
        bad_world_calls = bad_world_calls + 1
        error('attempted to use a retired world')
    end
end
local function effect(owner, handle)
    require_world(owner)
    local fx = effects[handle]
    if not fx or fx.world ~= owner or not fx.playing then
        invalid_handle_calls = invalid_handle_calls + 1
        error('attempted to use an invalid particle handle')
    end
    return fx
end
local function active_count(resource, owner)
    local count = 0
    for _, fx in pairs(effects) do
        if fx.playing and fx.hash == resource and fx.world == owner then count = count + 1 end
    end
    return count
end
local function find_at(resource, owner, x, y, z)
    for id, fx in pairs(effects) do
        local p = fx.position
        if fx.playing and fx.hash == resource and fx.world == owner and
           math.abs(p[1] - x) < 1e-4 and math.abs(p[2] - y) < 1e-4 and math.abs(p[3] - z) < 1e-4 then
            return id
        end
    end
    error(('missing particle %s at %.2f,%.2f,%.2f'):format(resource, x, y, z))
end
local camera_unit, camera = {}, {}
local pose = {}
local function shape(gui_arg, p1, p2, p3, layer, color)
    assert(gui_arg and not gui_arg.destroyed)
    require_world(gui_arg.world)
    local a, b, tip = xyz(p1), xyz(p2), xyz(p3)
    assert(a[2] == 0 and b[2] == 0 and tip[2] == 0)
    assert(a[1] + b[1] == 2 * tip[1] and b[1] - a[1] == 8)
    assert(a[3] == b[3] and a[3] - tip[3] == 7, 'the point must face down')
    assert(layer == 951 and color[1] == 255 and color[2] == 56 and color[3] == 200 and color[4] == 255,
           'expected the small blue-cyan triangle')
    return tip
end
local function count_triangles(g)
    if not g or g.destroyed then return 0 end
    local count = 0
    for _ in pairs(g.shapes) do count = count + 1 end
    return count
end

_G.stingray = {
    Application = {
        worlds = function()
            world_reads = world_reads + 1
            if fail_worlds then error('fixture: no world list') end
            return worlds
        end,
        main_world = function() return world end,
    },
    Vector3 = V3,
    Matrix4x4 = {
        translation = function(p) assert(p == pose); return vector(unpack(origin)) end,
        forward = function(p) assert(p == pose); return vector(unpack(direction)) end,
    },
    Camera = {
        world_to_screen = function(c, point)
            assert(c == camera)
            local p = xyz(point)
            return vector(960 + p[1], 540 + p[3], p[2])
        end,
    },
    Unit = {camera = function(u, i) assert(u == camera_unit and i == 1); return camera end},
    Color = function(alpha, red, green, blue) return {alpha, red, green, blue} end,
    IdString64 = {from_hex = function(id)
        assert(id == pulse_hash or id == aura_hash)
        local token = newproxy()
        hashes[token] = id
        return token
    end},
    World = {
        debug_camera_pose = function(w) require_world(w); assert(w == world); return pose end,
        units_by_resource = function(w, resource)
            require_world(w)
            assert(w == world and resource == 'core/units/camera')
            return {camera_unit}
        end,
        create_particles = function(...)
            local scale = select(5, ...)
            assert(type(scale) ~= 'number', 'numeric scale would crash the real game')
            assert(select('#', ...) == 3, 'World.create_particles must receive exactly three arguments')
            local w, hash, position = ...
            require_world(w)
            assert(w == world and hashes[hash], 'expected current world and a verified IdString64')
            next_effect = next_effect + 1
            local id = next_effect
            effects[id] = {world = w, hash = hashes[hash], position = xyz(position), playing = true}
            created[#created + 1] = effects[id]
            return id
        end,
        are_particles_playing = function(w, id)
            require_world(w)
            return effects[id] ~= nil and effects[id].world == w and effects[id].playing
        end,
        move_particles = function(...)
            assert(select('#', ...) == 3, 'move only needs world, id and position')
            local w, id, point = ...
            local fx = effect(w, id)
            assert(fx.hash == aura_hash)
            fx.position = xyz(point)
            moved[#moved + 1] = id
        end,
        destroy_particles = function(w, id)
            local fx = effect(w, id)
            if fail_destroy == id then error('fixture: require stop fallback') end
            fx.playing = false
            destroyed[#destroyed + 1] = id
        end,
        stop_spawning_particles = function(w, id)
            effect(w, id).playing = false
            stopped[#stopped + 1] = id
        end,
        create_screen_gui = function(w, scale, x, y)
            require_world(w)
            assert(w == overlay and scale == 'scale' and x == 1 and y == 1)
            gui = {world = w, shapes = {}}
            return gui
        end,
        destroy_gui = function(w, g)
            require_world(w)
            assert(g.world == w and not g.destroyed)
            g.destroyed = true
        end,
    },
    Gui = {
        resolution = function() return 1920, 1080 end,
        triangle = function(g, ...)
            next_triangle = next_triangle + 1
            g.shapes[next_triangle] = shape(g, ...)
            return next_triangle
        end,
        update_triangle = function(g, id, ...)
            assert(g.shapes[id])
            g.shapes[id] = shape(g, ...)
        end,
        destroy_triangle = function(g, id)
            require_world(g.world)
            assert(not g.destroyed and g.shapes[id])
            g.shapes[id] = nil
        end,
    },
}

-- The fixture catches the known crash signature and any other extra argument independently.
local create = stingray.World.create_particles
local id = stingray.IdString64.from_hex(pulse_hash)
local p = V3(0, 0, 0)
local ok, err = pcall(create, world, id, p, nil, 1.0)
assert(not ok and err:find('numeric scale', 1, true))
ok, err = pcall(create, world, id, p, nil)
assert(not ok and err:find('exactly three', 1, true))

local script_frame, bridge_ready, frame_buffer
local acks = {}
local on_ack
local poll_token, ack_token, module_token = {}, {}, {}
package.loaded.ffi = setmetatable({
    C = {
        GetModuleHandleA = function(name)
            assert(name == 'democratic_mind_control.dll')
            return module_token
        end,
        GetProcAddress = function(module, name)
            assert(module == module_token)
            if name == 'democratic_mind_control_frame_v1' then return poll_token end
            assert(name == 'democratic_mind_control_visual_ack_v1')
            return ack_token
        end,
    },
    cast = function(signature, token)
        if token == poll_token then
            assert(signature == 'int (*)(DmcVisualFrameV1 *, uint32_t)')
            return function(out, size)
                assert(size == 2064 and (not frame_buffer or out == frame_buffer))
                frame_buffer = out
                if not bridge_ready then return 0 end
                out[0] = script_frame
                return 1
            end
        end
        assert(signature == 'void (*)(uint32_t, uint32_t)' and token == ack_token)
        return function(epoch, serial)
            acks[#acks + 1] = {epoch, serial}
            if on_ack then on_ack(epoch, serial) end
        end
    end,
}, {__index = ffi})

local function previous(dt, token)
    previous_updates = previous_updates + 1
    return dt, token
end
_G.update = previous
assert(loadstring(addon, '@democratic_mind_control.lua'))()
local hook = assert(_G.update)
assert(hook ~= previous)
assert(loadstring(addon, '@democratic_mind_control.lua'))()
assert(_G.update == hook, 'addon discovery must not wrap update twice')

local function tick(dt)
    local a, b = update(dt or 0.016, 'vanilla result')
    assert(a == (dt or 0.016) and b == 'vanilla result', 'preserve the engine update chain')
    assert(bad_world_calls == 0 and invalid_handle_calls == 0, 'no stale handles may reach the engine')
end
local function acknowledged(epoch, serial)
    local got = acks[#acks]
    assert(got[1] == epoch and got[2] == serial, 'wrong epoch or pulse watermark')
end
tick()
assert(world_reads == 0 and #acks == 0 and previous_updates == 1)

script_frame = ffi.new('DmcVisualFrameV1')
assert(ffi.sizeof(script_frame) == 2064 and ffi.offsetof('DmcVisualFrameV1', 'pulses') == 1552)
assert(ffi.sizeof('DmcVisualMarkerV1') == 32 and ffi.sizeof('DmcVisualPulseV1') == 16)
local function marker(index, entity, resource, x, y, z)
    local m = script_frame.markers[index - 1]
    m.entity, m.resource = entity, resource
    m.position[0], m.position[1], m.position[2] = x, y, z
end
local function pulse(index, serial, x, y, z)
    local event = script_frame.pulses[index - 1]
    event.serial = serial
    event.position[0], event.position[1], event.position[2] = x, y, z
end
local unknown = 0xf0000123456789abULL
local charger = 0x1a7fcdff98c664b0ULL

bridge_ready = true
script_frame.epoch, script_frame.flags = 11, 0
tick()
assert(world_reads == 0 and #created == 0)
acknowledged(11, 0)

script_frame.flags, script_frame.marker_count, script_frame.pulse_count = 1, 1, 2
marker(1, 101, unknown, 0, 10, 1)
pulse(1, 1, 2, 8, 0)
pulse(2, 2, 0, 10, 1)
tick()
assert(#created == 0 and count_triangles(gui) == 1, 'show the triangle and wait for assets')
acknowledged(11, 0)
local _, tip = next(gui.shapes)
assert(math.abs(tip[3] - 543.6) < 1e-4, 'wild enemies use the 2.6 m fallback')

script_frame.flags, script_frame.marker_count = 3, 5
marker(2, 102, charger, 0, 49, 0)
marker(3, 103, unknown, 0, 50, 0)
marker(4, 104, unknown, 0, 50.1, 0)
marker(5, 105, unknown, 0, -10, 0)
tick()
assert(#created == 6 and active_count(aura_hash, world) == 4 and count_triangles(gui) == 3)
find_at(pulse_hash, world, 2, 8, 0)
find_at(pulse_hash, world, 0, 10, 1)
local wild_id = find_at(aura_hash, world, 0, 10, 3.6)
local charger_id = find_at(aura_hash, world, 0, 49, 3.4)
find_at(aura_hash, world, 0, 50, 2.6)
find_at(aura_hash, world, 0, -10, 2.6)
acknowledged(11, 2)

marker(1, 101, unknown, 3, 11, 2)
tick()
assert(#created == 6 and #moved == 4 and next_triangle == 3, 'move existing handles and retain screen shapes')
assert(find_at(aura_hash, world, 3, 11, 4.6) == wild_id)
assert(active_count(pulse_hash, world) == 2, 'do not replay a retained bridge pulse')

-- The native snapshot omits dead entities. Move one other target beyond 50 m in the same frame.
fail_destroy = charger_id
marker(2, 103, unknown, 0, 50.1, 0)
marker(3, 105, unknown, 0, -10, 0)
script_frame.marker_count = 3
tick()
assert(active_count(aura_hash, world) == 2 and count_triangles(gui) == 1 and #destroyed == 1)
assert(#stopped == 1 and stopped[1] == charger_id, 'failed immediate GUI-independent destroy must stop emitting')
assert(effects[wild_id].playing)

-- A retired handle is never moved, and the same converted entity can get a new loop.
effects[wild_id].playing = false
tick(1.1)
assert(find_at(aura_hash, world, 3, 11, 4.6) ~= wild_id)
origin = {100, 0, 0}
tick()
assert(active_count(aura_hash, world) == 0 and count_triangles(gui) == 0)
origin = {0, 0, 0}
tick()
assert(active_count(aura_hash, world) == 2 and count_triangles(gui) == 1)

-- Switch while the old world can still be safely addressed. Drop its queued pulse and all its handles.
local old_gui = gui
script_frame.pulse_count = 1
pulse(1, 3, 0, 0, 0)
world, worlds = world_b, {world_a, world_b, overlay}
tick()
assert(old_gui.destroyed and active_count(aura_hash, world_a) == 0 and active_count(pulse_hash, world_a) == 0)
assert(active_count(aura_hash, world_b) == 0 and active_count(pulse_hash, world_b) == 0)
acknowledged(11, 3)
tick()
assert(gui.world == overlay and active_count(aura_hash, world_b) == 2 and active_count(pulse_hash, world_b) == 0)

-- Change epoch after the old worlds are already gone. No stale engine API use is permitted.
old_gui = gui
overlay = {}
world, worlds = world_c, {world_c, overlay}
script_frame.epoch, script_frame.pulse_count, script_frame.marker_count = 12, 1, 1
pulse(1, 1, 1, 2, 3)
tick()
assert(not old_gui.destroyed, 'the engine owns GUI retirement after a world disappears')
assert(count_triangles(gui) == 1 and active_count(aura_hash, world_c) == 1 and active_count(pulse_hash, world_c) == 1)
acknowledged(12, 1)

-- Keep the world live through mission exit, and let the native release run only after cleanup.
script_frame.flags, script_frame.pulse_count = 0, 0
on_ack = function(epoch, serial)
    assert(epoch == 12 and serial == 1)
    assert(gui.destroyed and active_count(aura_hash, world_c) == 0 and active_count(pulse_hash, world_c) == 0)
end
tick()
on_ack = nil
acknowledged(12, 1)

-- The fixed snapshot capacity also bounds creation if the count is corrupt.
script_frame.epoch, script_frame.flags, script_frame.marker_count, script_frame.pulse_count = 13, 3, 100, 100
for i = 1, 48 do marker(i, i, unknown, 0, 10, i / 10) end
for i = 1, 32 do pulse(i, i, 0, 10, i / 10) end
tick()
assert(active_count(aura_hash, world_c) == 48 and active_count(pulse_hash, world_c) == 32)
acknowledged(13, 32)

-- A failed world-list read cannot prove the old world is gone.
script_frame.flags, script_frame.pulse_count = 0, 0
fail_worlds = true
local destroyed_before = #destroyed
local acks_before = #acks
tick()
assert(#destroyed == destroyed_before and #acks == acks_before)
-- Once the list confirms retirement, acknowledge without touching stale handles.
fail_worlds, worlds = false, {}
tick()
assert(#destroyed == destroyed_before and #acks == acks_before + 1)
acknowledged(13, 32)

package.loaded.ffi = ffi
print('LuaJIT visual regression passed')
