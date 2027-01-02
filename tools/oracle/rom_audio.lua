-- Read-only taps. DCS PM addresses are words, 6809 addresses are bytes.
local machine = manager.machine
local adpcm = machine.devices[":adpcm:cpu"]
local cpu = adpcm or machine.devices[":dcs:dcs"]
local pc, cur = cpu.state["PC"], cpu.state["CURPC"]
local region = machine.memory.regions[adpcm and ":adpcm:cpu" or ":dcs"]
local bank = machine.memory.banks[adpcm and ":adpcm:rombank" or ":dcs:databank"]
local fetch, reads = {}, {}
local commands = {}
local bus = trace_bus and assert(io.open("dcs_bus","wb"))
local transfers = 0
local read_dac
if bus or trace_speaker then
    local speaker=assert(io.open("dcs_speaker","wb"))
    assert(machine.sounds[":mono"]).hook=true
    emu.register_sound_update(function(data)
        local channels=assert(data[":mono"])
        assert(#channels==1)
        local samples=channels[1]
        local t=math.floor(machine.time:as_double()*1e9+0.5)
        assert(speaker:write(string.pack("<I8I4",t,#samples)))
        for _,v in ipairs(samples) do assert(speaker:write(string.pack("<f",v))) end
    end)
    speaker_stop=emu.add_machine_stop_notifier(function() assert(speaker:close()) end)
end
if bus then
    local function item(suffix)
        local found
        for name,index in pairs(machine.devices[":dcs:dac"].items) do
            if name:sub(-#suffix-1)=="/"..suffix then assert(not found); found=emu.item(index) end
        end
        return assert(found,suffix)
    end
    local ring,write = item("m_buffer"),item("m_bufin")
    assert(ring.size==4)
    local previous=assert(write:read(0))
    assert(previous==0)
    local hex={}
    for i=0,255 do hex[string.char(i)]=string.format("%02x",i) end
    read_dac=function()
        local at=assert(write:read(0))
        local data=""
        if at<previous then
            data=ring:read_block(previous*4,(ring.count-previous)*4)
            previous=0
        end
        if at>previous then data=data..ring:read_block(previous*4,(at-previous)*4) end
        previous=at
        print("DCS_DAC "..math.floor(machine.time:as_double()*1e9+0.5).." "..(data:gsub(".",hex)))
    end
    audio_ring=emu.add_machine_frame_notifier(read_dac)
    -- A write disabling SPORT1 or its autobuffer resets m_bufin. Read the
    -- remaining entries before the device handles the write, even mid-frame.
    audio_control=cpu.spaces["data"]:install_write_tap(0x3fe0,0x3fff,"dac_stop",function(a,d,m)
        if (a==0x3fff and d&0x800==0) or (a==0x3fef and d&2==0) then
            assert(m==0xffff)
            read_dac()
            previous=0
        end
    end)
end
local function record(address,value)
    assert(bus:write(string.pack("<I8I4I2I2",math.floor(machine.time:as_double()*1e9+0.5),address,cur.value,value)))
    transfers=transfers+1
end
local frame, frames = nil, 0
local function finish_frame()
    if frame then
        print("DCS_FRAME "..frame.base.." "..frame.first.." "..frame.after)
        frames = frames + 1
    end
end
local function mark(offset)
    local block = offset >> 5
    reads[block] = (reads[block] or 0) | (1 << (offset & 31))
end
local failed = false
if trace_u3 then
    local f = assert(io.open("u3_bus","wb"))
    local commands, events = 0, 0
    local function cycles(rate) return math.floor(machine.time:as_double()*rate+0.5) end
    u3_commands = machine.devices[":maincpu"].spaces["program"]:install_write_tap(0x01d01030,0x01d0103f,"commands",function(a,d,m)
        if m~=65535 or a~=0x01d01030 then failed=true end
        print("U3_COMMAND "..cycles(6250000).." "..d)
        commands=commands+1
    end)
    local function transfer(a,d,m,write)
        if m~=255 then failed=true end
        assert(f:write(string.pack("<I8I2I2BBB",cycles(2000000),cur.value,a,d,bank.entry,write)))
        events=events+1
    end
    local io_space = cpu.spaces["program"]
    u3_writes = io_space:install_write_tap(0x2000,0x3fff,"io_write",function(a,d,m) transfer(a,d,m,1) end)
    u3_reads = io_space:install_read_tap(0x2000,0x3fff,"io_read",function(a,d,m) transfer(a,d,m,0) end)
    u3_end = emu.add_machine_stop_notifier(function()
        assert(f:close())
        print("U3_BUS "..commands.." "..events)
    end)
end
local clip, samples = nil, 0
local function finish_clip()
    if clip then
        print("DAC "..clip.record.." "..clip.first.." "..clip.count.." "..clip.repeated)
        samples = samples + clip.count
    end
end
if adpcm then
    audio_pm = cpu.spaces["program"]:install_read_tap(0x4000,0xffff,"u3",function(a,d,m)
        local b = a < 0xc000 and bank.entry or 0
        local off = a < 0xc000 and b*0x8000+a-0x4000 or a+0x30000
        if m ~= 255 or d ~= region:read_u8(0x10000+off) then failed = true end
        local start = cur.value
        if a < 0xc000 then
            if start == 0xe4fc then
                finish_clip()
                clip = {record=off,first=-1,count=0,repeated=0}
            elseif start == 0xdd2a then
                if not clip then failed = true; return end
                if clip.count == 0 then
                    clip.first = off
                elseif off == clip.last then
                    clip.repeated = clip.repeated + 1
                elseif off ~= clip.last+1 then
                    failed = true
                end
                clip.last = off
                clip.count = clip.count + 1
            end
        end
        if a == start and pc.value == a+1 then
            fetch[(b << 16) | a] = d
        elseif start >= 0x4000 and pc.value > start and pc.value <= start+5
                and a ~= 0xffff and (a < start or a >= start+5) then
            -- Exclude instruction operands and dummy reads of the reset vector.
            mark(off)
        end
    end)
else
    local page, last = 0, {}
    audio_pm = cpu.spaces["program"]:install_read_tap(0,0x3fff,"pm",function(a,d,m)
        -- A cached pair has already been witnessed on this page. PM reads
        -- from a different instruction must never populate this cache.
        if a ~= 0 and last[a] == d then return end
        if a ~= pc.value or a ~= cur.value then return end
        if a == 0 and page ~= bank.entry then page, last = bank.entry, {} end
        last[a] = d
        local key = (page << 16) | a
        if m ~= 0xffffffff or d > 0xffffff then failed = true end
        if not fetch[key] then fetch[key] = {} end
        fetch[key][d] = true
    end)
    local socket_size = region.size == 0xc00000 and 0x80000 or 0x100000
    local reader = socket_size == 0x80000 and 0x34f or 0x352
    local delta = socket_size == 0x80000 and 0 or 1
    if bus then
        -- Keep autobuffer DM separate from the four megabytes of banked ROM.
        audio_buffer = cpu.spaces["data"]:install_read_tap(0xc00,0xddf,"buffer",function(a,d,m)
            if m ~= 0xffff then failed = true end
            record(0x400000+a,d)
        end)
    end
    local payload = {[0x964]=true,[0x966]=true,[0x9aa+delta]=true,[0x9ac+delta]=true,
                     [0x9e4+delta]=true,[0x9e6+delta]=true,[0xa32+2*delta]=true,[0xa33+2*delta]=true}
    audio_dm = cpu.spaces["data"]:install_read_tap(0x2000,0x2fff,"dm",function(a,d,m)
        local off = bank.entry*0x1000 + a-0x2000
        if m ~= 0xffff or d & 255 ~= region:read_u8(2*off) then failed = true end
        if bus then record(off,d) end
        -- MK2 reloads each 512 KiB chip twice into its own 1 MiB lane.
        mark((off >> 20)*socket_size + off%socket_size)
        if page == 1 and off >= 0x4040 then
            local source = cur.value
            if source == 0x862 then
                finish_frame()
                frame = {base=off-2, first=-1, after=-1}
            elseif payload[source] then
                if not frame then failed = true; return end
                if frame.first < 0 then frame.first,frame.after = off,off end
                if off ~= frame.after then failed = true end
                frame.after = off+1
            end
            if (source == reader and off < 0x24000) or (source == 0x88e and off == 0x4046)
                    or (source == 0x890 and off == 0x4047) then
                commands[off] = true
            end
        end
    end)
end
audio_stop = emu.add_machine_stop_notifier(function()
    assert(not failed)
    if adpcm then
        finish_clip()
        print("SAMPLES "..samples)
    else
        local n = 0
        for offset in pairs(commands) do print("DCS_READ "..offset); n = n+1 end
        print("DCS_COUNT "..n)
        finish_frame()
        print("DCS_FRAMES "..frames)
        if bus then read_dac(); assert(bus:close()); print("DCS_BUS "..transfers) end
    end
    local f = assert(io.open("fetch","wb"))
    local n, blocks = 0, 0
    for key,words in pairs(fetch) do
        if adpcm then words = {[words]=true} end
        for word in pairs(words) do
            assert(f:write(string.pack("<I4I4I4",key >> 16,key & 0xffff,word)))
            n = n+1
        end
    end
    assert(f:close())
    f = assert(io.open("reads","wb"))
    for block,mask in pairs(reads) do
        assert(f:write(string.pack("<I4I4",block,mask)))
        blocks = blocks+1
    end
    assert(f:close())
    print("AUDIO "..n.." "..blocks)
end)
