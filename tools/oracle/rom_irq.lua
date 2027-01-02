-- Loaded only for --irq. Follow the transfer, both vector reads, handler
-- entry, the saved frame at RETI and the next instruction after the pop.
local sp,st=cpu.state.SP,cpu.state.ST
local ram=cpu.spaces["program"]
local vectors={VECTORS}
local returns={RETURNS}
local before,active,low
local function cycles()
    return math.floor(manager.machine.time:as_double()*6250000+0.5)
end
local function long(a)
    assert(a>=0x01000000 and a<=0x013fffe0 and a&15==0)
    return ram:read_u16(a) | (ram:read_u16(a+16)<<16)
end
local function irq_read(off,data)
    if source and vectors[off] then
        low={vector=off,word=data,at=cycles(),base=sp.value,status=st.value,pc=pc.value}
        low.saved=long(low.base+32)
        low.flags=long(low.base)
        if low.base+96==before.sp then low.link=long(low.base+64) end
    elseif low and off==low.vector+16 then
        low.handler=low.word | (data<<16)
    end
    if off~=cur.value or pc.value~=((off+16)&0xffffffff) then return end
    if active then
        if active.exit then
            local r=active
            print("RESUME "..table.concat({r.id,r.exit,r.pop,cycles(),off,sp.value,st.value}," "))
            active=nil
        elseif returns[off] and sp.value==active.base then
            active.exit,active.pop=off,cycles()
            assert(long(active.base)==active.flags and long(active.base+32)==active.saved)
        end
    end
    if source and predicted~=off then
        local id=interrupted+1
        assert(low and low.handler and before and not active,"Unresolved vector at interruption "..id)
        low.id=id
        print("VECTOR "..table.concat({id,source,predicted,before.at,before.sp,before.st,
              low.vector,low.handler,low.at,low.pc,low.base,low.status,low.saved,low.flags,
              off,cycles(),sp.value,st.value,low.link or -1}," "))
        active=low
    end
    low=nil
    if indirect[off] then before={at=cycles(),sp=sp.value,st=st.value} end
end
