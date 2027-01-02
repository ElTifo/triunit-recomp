-- Read-only TMS34010 probe. All program addresses are bit addresses.
local cpu=manager.machine.devices[":maincpu"]
local program=assert(manager.machine.memory.regions[":maincpu"])
local cur,pc=assert(cpu.state.CURPC),assert(cpu.state.PC)
local targets={TARGETS}
local indirect={INDIRECT}
local readers={READERS}
local lanes={}
for site,r in pairs(readers) do
    r[1]=assert(cpu.state[r[1]])
    lanes[site]={}
end
for site,reg in pairs(indirect) do indirect[site]=assert(cpu.state[reg],reg) end
local fetch,reads,edges={},{},{}
local frame,source,predicted,interrupted=0,nil,nil,0
local cycle,transfers=0,0
local due,done=false,false
--IRQ_INIT
watch_frame=emu.add_machine_frame_notifier(function()
    frame=frame+1
    if stream and not done and manager.machine.time:as_double()>=stop_second then due=true end
end)
watch_reads=cpu.spaces["program"]:install_read_tap(0xff800000,0xffffffff,"candidate",function(off,data,mask)
    if mask~=0xffff then return end
--IRQ_READ
    -- Repeated fetches can still be destinations, indirect calls or data reads.
    if not due and not source and fetch[off] and not indirect[off] and not targets[off] then return end
    local start=cur.value
    if off==start and pc.value==((start+16)&0xffffffff) then
        if due and cpu.state.ST.value & 0x02000000 == 0 then
            local row={math.floor(manager.machine.time:as_double()*6250000+0.5),off,cpu.state.ST.value}
            for i=0,14 do row[#row+1]=cpu.state["A"..i].value end
            row[#row+1]=cpu.state.SP.value
            for i=0,14 do row[#row+1]=cpu.state["B"..i].value end
            print("BOUNDARY "..table.concat(row," "))
            due,done=false,true
        end
        if source then
            if stream then
                transfers=transfers+1
                assert(transfers<=2000000)
                print("IND "..cycle.." "..source.." "..off)
            end
            if predicted==off then
                local row=edges[source]
                if not row then row={}; edges[source]=row end
                row[off]=true
            else
                interrupted=interrupted+1
                if interrupted==1 then print("OTHER "..source.." "..predicted.." "..off) end
            end
            source=nil
        end
        if not fetch[off] then
            fetch[off]=true
            if targets[off] then print("HIT "..off.." "..frame) end
        end
        local reg=indirect[off]
        if reg then
            source,predicted=off,reg.value & 0xfffffff0
            if stream then cycle=math.floor(manager.machine.time:as_double()*6250000+0.5) end
        end
    elseif (off<start or off>=start+80) and fetch[start] then
        if targets[off] and not reads[off] then print("READER "..off.." "..start); reads[off]=true end
        local reader=readers[start]
        if reader then
            -- These source registers are incremented after the read. Only
            -- credit whole bytes both consumed and seen in this bus word.
            local first=reader[1].value
            local width=FIXED_WIDTH or ((cpu.state.ST.value >> reader[2]) & 31)
            local after=first+(width==0 and 32 or width)
            local used=0
            if first<=off and after>=off+8 then used=1 end
            if first<=off+8 and after>=off+16 then used=used|2 end
            if used~=0 then
                assert(data==program:read_u16((off-0xff800000)//8))
                local row=lanes[start]
                row[off]=(row[off] or 0)|used
            end
        end
    end
end)
watch_stop=emu.add_machine_stop_notifier(function()
    local out=assert(io.open("addresses","wb"))
    local count,n=0,0
    for kind,group in ipairs({fetch,reads}) do
        for a in pairs(group) do
            assert(out:write(string.pack("<I4I4",a,kind)))
            count=count+1
        end
    end
    assert(out:close())
    for a,row in pairs(edges) do
        for b in pairs(row) do print("EDGE "..a.." "..b); n=n+1 end
    end
    print("ADDRESSES "..count)
    local words=0
    for p,row in pairs(lanes) do
        for a,m in pairs(row) do print("LANE "..p.." "..a.." "..m); words=words+1 end
    end
    print("WORDS "..words)
    print("WATCH "..frame.." "..n.." "..interrupted.." "..(source and 1 or 0).." "..transfers)
end)
