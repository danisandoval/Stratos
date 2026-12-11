-- BizHawk oracle trace: one run of the original game from power-on, with optional scripted input.
-- Run (from the repo root):
--   set STRATOS_TRACE_OUT=local/oracle/<name>   (folder, created by the caller; relative to the repo root)
--   set STRATOS_TRACE_FRAMES=3600               (frames to run)
--   set STRATOS_TRACE_INPUT=local/oracle/x.inp   (optional; lines "<frame> <button>[,<button>...]", held that frame)
--   set STRATOS_TRACE_DUMPS=300,600,1200         (optional; frames whose Work RAM-H/-L are dumped to .bin)
--   local\tools\BizHawk-2.11.1\EmuHawk.exe "local\Sega Rally Championship (USA).chd" --lua=<abs path of this file>
-- Writes into the out folder (derived from the game, never committed):
--   scenes.tsv    every change of "scene/mode": the main-loop scene pointer (0x060A001C) and the game
--                 mode byte 0x060AA807 that scene 0x0600D710 dispatches on: frame, old, new
--   handlers.tsv  every change of the menu handler pointer 0x060A8800, same columns
--   hashes.tsv    every 60 frames: frame, SHA-256 of Work RAM-H and of Work RAM-L
--   wramh_<frame>.bin / wraml_<frame>.bin at the dump frames (Saturn byte order), with vdp1_, vdp1fb_, vdp2_
--                 and cram_<frame>.bin (VDP1 RAM and framebuffer, VDP2 RAM and colour RAM) and dump_<frame>.png
--                 plus dump_<frame+1>.png screenshots
--   buttons.txt   the joypad button names this core accepts
--   result.txt    ok / error
-- Input is applied with joypad.set each frame, so a run is a pure function of the input file: running it
-- twice must give identical hashes (checked by tools/oracle/compare_runs.py).

local root = "../../"  -- BizHawk runs scripts with their own folder (tools/oracle/) as the current directory
local function env(name, default)
    local v = os.getenv(name)
    if v == nil or v == "" then return default end
    return v
end

local out = root .. env("STRATOS_TRACE_OUT", "local/oracle/trace") .. "/"
local frames = tonumber(env("STRATOS_TRACE_FRAMES", "3600"))
local input_path = env("STRATOS_TRACE_INPUT", nil)
local shot_every = tonumber(env("STRATOS_TRACE_SHOT_EVERY", "0"))  -- screenshot every N frames (0 = none)
local dumps = {}
for n in string.gmatch(env("STRATOS_TRACE_DUMPS", ""), "%d+") do dumps[tonumber(n)] = true end

-- Probe injection (tools/oracle/vdp1probe.py): "<first>-<last>:<file>[;...]", files relative to the repo root.
-- Every frame from first to last the file's chunks are written (after the frame, before its dumps): a 4-byte
-- big-endian address (bit 31 set: Work RAM High, else VDP1 RAM), a 4-byte length, the bytes.
local injects = {}
for a, b, path in string.gmatch(env("STRATOS_TRACE_INJECT", ""), "(%d+)-(%d+):([^;]+)") do
    local f = assert(io.open(root .. path, "rb"))
    local data = f:read("*a")
    f:close()
    local chunks = {}
    local p = 1
    while p + 8 <= #data do
        local b1, b2, b3, b4, l1, l2, l3, l4 = string.byte(data, p, p + 7)
        local addr = ((b1 * 256 + b2) * 256 + b3) * 256 + b4
        local len = ((l1 * 256 + l2) * 256 + l3) * 256 + l4
        local bytes = {}
        for i = 1, len do bytes[i] = string.byte(data, p + 7 + i) end
        local domain = "VDP1 Ram"
        if addr >= 0x80000000 then
            domain = "Work Ram High"
            addr = addr - 0x80000000
        end
        chunks[#chunks + 1] = {addr = addr, bytes = bytes, domain = domain}
        p = p + 8 + len
    end
    injects[#injects + 1] = {first = tonumber(a), last = tonumber(b), chunks = chunks}
end

local H, L = "Work Ram High", "Work Ram Low"
local first_input = nil
local shot_next = nil

local function u32(domain, addr)
    local b = memory.read_bytes_as_array(addr, 4, domain)
    return ((b[1] * 256 + b[2]) * 256 + b[3]) * 256 + b[4]
end

local function dump(domain, path)
    local f = assert(io.open(path, "wb"))
    local size = memory.getmemorydomainsize(domain)
    local chunk = 0x10000
    for base = 0, size - 1, chunk do
        local bytes = memory.read_bytes_as_array(base, chunk, domain)
        local parts = {}
        for i = 1, chunk, 4096 do
            parts[#parts + 1] = string.char(table.unpack(bytes, i, math.min(i + 4095, chunk)))
        end
        f:write(table.concat(parts))
    end
    f:close()
end

local function load_input(path)
    local by_frame = {}
    if not path then return by_frame end
    local f = assert(io.open(root .. path, "r"))
    for line in f:lines() do
        -- "<frame> <buttons>", "<first>-<last> <buttons>" or "<first>-<last>/<period>x<hold> <buttons>"
        -- (from first to last, every period frames, held for hold frames). '#' starts a comment.
        line = line:gsub("#.*", "")
        local a, b, period, hold, buttons = line:match("^%s*(%d+)-(%d+)/(%d+)x(%d+)%s+(%S+)")
        if not a then
            a, b, buttons = line:match("^%s*(%d+)-(%d+)%s+(%S+)")
            period, hold = nil, nil
        end
        if not a then
            a, buttons = line:match("^%s*(%d+)%s+(%S+)")
            b = a
        end
        if a then
            local set = {}
            for name in buttons:gmatch("[^,]+") do set[(name:gsub("_", " "))] = true end
            a, b = tonumber(a), tonumber(b)
            period, hold = tonumber(period or 1), tonumber(hold or 1)
            for f = a, b do
                if (f - a) % period < hold then
                    local cur = by_frame[f] or {}
                    for k, _ in pairs(set) do cur[k] = true end
                    by_frame[f] = cur
                end
            end
        end
    end
    f:close()
    return by_frame
end

local function main()
    local input = load_input(input_path)
    -- STRATOS_TRACE_ALIGN_PORT=<port run folder> (relative to the repo root): the input script is in port fields
    -- (stratos run --autodrive records one) and is played in step with game events, the mirror of stratos run
    -- --input-align: the n-th time the oracle enters a scene/mode state, or a race frame counter key, lines up
    -- with the n-th time the port did (its scenes.tsv and counters.tsv), and later frames keep that offset.
    local port_events = nil
    local offset, anchored = 0, false  -- no input before the first shared event (the port has no BIOS boot)
    local align_dir = env("STRATOS_TRACE_ALIGN_PORT", nil)
    if align_dir then
        port_events = {}
        local function load_events(name, pattern, prefix)
            local fh = io.open(root .. align_dir .. "/" .. name, "r")
            if not fh and prefix then return end  -- handlers.tsv: older port runs have none
            assert(fh, "cannot read " .. name)
            fh:read("*l")
            for line in fh:lines() do
                local frame, key = line:match(pattern)
                if frame then
                    key = (prefix or "") .. key
                    local list = port_events[key] or {}
                    list[#list + 1] = tonumber(frame)
                    port_events[key] = list
                end
            end
            fh:close()
        end
        load_events("scenes.tsv", "^(%d+)\t%S+\t(%S+)")
        load_events("counters.tsv", "^(%d+)\t(%S+)")
        -- Menu handlers (0x060A8800) re-anchor too, as stratos run --input-align does ("h:<pointer>"): the oracle's
        -- menus start running up to ~90 frames after their scene event, so a press keyed to the scene alone can
        -- fall before the menu reads the pad.
        load_events("handlers.tsv", "^(%d+)\t%S+\t(%S+)", "h:")
    end
    local seen_events = {}
    local function event(key, f)
        -- Only the game's own states (scene pointers 0x06...): the BIOS boot is the oracle's alone.
        if not port_events or key:gsub("^h:", ""):sub(1, 2) ~= "06" then return end
        local n = (seen_events[key] or 0) + 1
        seen_events[key] = n
        local list = port_events[key]
        if list and list[n] then offset, anchored = list[n] - f, true end
    end
    for k, _ in pairs(input) do
        if first_input == nil or k < first_input then first_input = k end
    end
    local bf = assert(io.open(out .. "buttons.txt", "w"))
    local names = {}
    for k, _ in pairs(joypad.get()) do names[#names + 1] = k end
    table.sort(names)
    for _, k in ipairs(names) do bf:write(k .. "\n") end
    bf:close()

    client.speedmode(6400)
    if client.invisibleemulation then client.invisibleemulation(true) end
    local scenes = assert(io.open(out .. "scenes.tsv", "w"))
    scenes:write("frame\told\tnew\n")
    local handlers = assert(io.open(out .. "handlers.tsv", "w"))
    handlers:write("frame\told\tnew\n")
    local last_handler = nil
    local hashes = assert(io.open(out .. "hashes.tsv", "w"))
    hashes:write("frame\twram_h_sha256\twram_l_sha256\n")
    local last = nil
    -- counters.tsv: every change of the race frame counter 0x060AA168, keyed by the scene/mode state, how many
    -- times that state had been entered and the value ("06011170/00#1@0000012c"). A race is one scene/mode state
    -- for minutes while the oracle spends a varying number of frames per race frame, so stratos run
    -- --input-align re-anchors on these too (src/app/input_script.h).
    local counters = assert(io.open(out .. "counters.tsv", "w"))
    counters:write("frame\tkey\n")
    local entered = {}
    local last_counter = nil
    local cars, cars_prev = nil, nil
    if os.getenv("STRATOS_TRACE_CARS") == "1" then cars = assert(io.open(out .. "cars.bin", "wb")) end
    -- watch.tsv (STRATOS_TRACE_WATCH="060a8c61:1,060aa994:2"): each change of these work RAM-H values (size 1, 2
    -- or 4 bytes), as stratos run --watch writes it: frame, address, value (hex).
    local watches, watch = {}, nil
    local watch_list = env("STRATOS_TRACE_WATCH", "")
    if watch_list ~= "" then
        watch = assert(io.open(out .. "watch.tsv", "w"))
        watch:write("frame\taddress\tvalue\n")
        for item in watch_list:gmatch("[^,]+") do
            local a, s = item:match("^(%x+):(%d)$")
            watches[#watches + 1] = { addr = tonumber(a, 16), size = tonumber(s), last = nil }
        end
    end
    while emu.framecount() < frames do
        local f = emu.framecount()
        local pad = input[f + offset]
        -- A pad set here reaches the game's pad record (0x060AA990) two frames on, the port's one field on (its
        -- pads are for the field about to run). In a race (work started by the vblank-out) port fields are played
        -- one frame early (c1_bpad: the first steer of a 2P race landed one race frame late without this); in
        -- menus the two offsets cancel, as for stratos run's oracle scripts (src/app/input_script.h, race_lag):
        -- with the frame early in menus too, every menu press moved the oracle one frame ahead of the port
        -- (d1_ta5 A at port 19700: event offset 1868 -> 1867; d1_bat3 B at 17800: 1986 -> 1985).
        local race = last and (last:sub(1, 8) == "06011170" or last:sub(1, 8) == "06011108")
        if port_events and race then pad = input[f + offset + 1] end
        if port_events and not anchored then pad = nil end
        if pad then joypad.set(pad) end  -- names carry their "P1 " prefix: no controller argument
        if input[f] then
            if f == first_input then
                local seen = {}
                for k, v in pairs(joypad.get()) do if v == true then seen[#seen + 1] = k end end
                local df = assert(io.open(out .. "input_check.txt", "w"))
                df:write(string.format("frame %d: set %d buttons, joypad.get reports pressed: %s\n", f,
                    #input[f] and 0 or 0, table.concat(seen, ",")))
                df:close()
            end
        end
        emu.frameadvance()
        f = emu.framecount()
        for _, inj in ipairs(injects) do
            if f >= inj.first and f <= inj.last then
                for _, c in ipairs(inj.chunks) do memory.write_bytes_as_array(c.addr, c.bytes, c.domain) end
            end
        end
        -- The scene pointer, then the mode byte that scene 0x0600D710 dispatches on (0x060AA807).
        local scene = string.format("%08x/%02x", u32(H, 0x0A001C), memory.read_u8(0x0AA807, H))
        if scene ~= last then
            scenes:write(string.format("%d\t%s\t%s\n", f, last or "-", scene))
            scenes:flush()
            last = scene
            entered[scene] = (entered[scene] or 0) + 1
            event(scene, f)
        end
        local counter = u32(H, 0x0AA168)
        if counter ~= last_counter then
            local key = string.format("%s#%d@%08x", scene, entered[scene], counter)
            counters:write(string.format("%d\t%s\n", f, key))
            last_counter = counter
            event(key, f)
            -- cars.bin (STRATOS_TRACE_CARS=1): the car objects 0x060B0000..0x060B3FFF as they were in the last
            -- frame before each race frame counter change in a race (a race frame can end mid-frame here), as records
            -- of that frame's counter (4 bytes, big-endian) and the 0x4000 bytes, the same as stratos run --cars-log
            -- writes, for tools/oracle/carcmp.py.
            if cars and cars_prev then cars:write(cars_prev) end
        end
        cars_prev = nil
        if cars and (scene:sub(1, 8) == "06011170" or scene:sub(1, 8) == "06011108") then  -- the race, the 2P race
            local a = memory.read_bytes_as_array(0x0B0000, 0x4000, H)
            local s = (a[0] ~= nil) and 0 or 1
            local parts = { string.char((counter >> 24) & 255, (counter >> 16) & 255, (counter >> 8) & 255,
                counter & 255) }
            for i = s, s + 0x4000 - 1, 4096 do parts[#parts + 1] = string.char(table.unpack(a, i, i + 4095)) end
            cars_prev = table.concat(parts)
        end
        for _, w in ipairs(watches) do
            local o = w.addr & 0xFFFFF
            local v = w.size == 1 and memory.read_u8(o, H) or (w.size == 2 and memory.read_u16_be(o, H) or u32(H, o))
            if v ~= w.last then
                watch:write(string.format("%d\t%08x\t%x\n", f, w.addr, v))
                w.last = v
            end
        end
        -- The menus' current handler (0x060A8800): a menu scene sets its pointer before it loads, so the
        -- handler is the event that says when the menu runs.
        local handler = string.format("%08x", u32(H, 0x0A8800))
        if handler ~= last_handler then
            handlers:write(string.format("%d\t%s\t%s\n", f, last_handler or "-", handler))
            handlers:flush()
            last_handler = handler
            event("h:" .. handler, f)
        end
        if shot_every > 0 and f % shot_every == 0 then client.screenshot(out .. string.format("shot_%05d.png", f)) end
        if f % 60 == 0 then
            hashes:write(string.format("%d\t%s\t%s\n", f, memory.hash_region(0, 0x100000, H),
                memory.hash_region(0, 0x100000, L)))
        end
        if dumps[f] then
            dump(H, out .. string.format("wramh_%d.bin", f))
            dump(L, out .. string.format("wraml_%d.bin", f))
            -- Video memory for renderer checks, with the screenshot of this frame and of the next. The VDP2
            -- state dumped at f is what dump_<f+1>.png shows (D0002 "Presentation phase"): it equals the port's
            -- vdp2disp_<f - k>, k = the race counter offset (frame - field), and dump_<f+1>.png its frame_<f - k>.
            dump("VDP1 Ram", out .. string.format("vdp1_%d.bin", f))
            dump("VDP1 Framebuffer", out .. string.format("vdp1fb_%d.bin", f))
            dump("VDP2 Ram", out .. string.format("vdp2_%d.bin", f))
            dump("VDP2 CRam", out .. string.format("cram_%d.bin", f))
            client.screenshot(out .. string.format("dump_%d.png", f))
            shot_next = f + 1
        elseif shot_next == f then
            client.screenshot(out .. string.format("dump_%d.png", f))
        end
    end
    scenes:close()
    counters:close()
    if cars then cars:close() end
    if watch then watch:close() end
    handlers:close()
    hashes:close()
end

local ok, err = pcall(main)
local log = io.open(out .. "result.txt", "w")
if log then
    log:write(ok and "ok\n" or ("error: " .. tostring(err) .. "\n"))
    log:close()
end
client.exit()
