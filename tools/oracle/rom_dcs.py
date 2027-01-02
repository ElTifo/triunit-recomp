"""DCS command directories and compressed stream extents in authenticated sockets.

Format background: https://github.com/mjrgh/DCSExplorer
The local images supply the layout, prefix trees and bit widths. No sample output.
"""
from collections import defaultdict
from pathlib import Path
import hashlib
import os
import struct
import subprocess

from tools.quality import cpp_build, run as q


def directory(data):
    # The initialization image reads the command limit at PM 088E/0890.
    # The three-byte directory base and the limit are independent of the
    # following table's pointer. Require both extents to agree.
    start = int.from_bytes(data[0x4040:0x4043],'big')
    next_table = int.from_bytes(data[0x4043:0x4046],'big')
    count = int.from_bytes(data[0x4046:0x4048],'big')
    end = start+3*count
    if not 0x4048 <= start < end <= len(data) or end != next_table:
        raise ValueError('DCS command directory bounds differ')
    pointers = {p:int.from_bytes(data[p:p+3],'big') for p in range(start,end,3)}
    headers = {p for p in pointers.values() if p >> 16 != 0xff}
    if not headers or any(not end <= p < len(data)-1 or data[p] not in (1,2) for p in headers):
        raise ValueError('DCS command header outside the identified types')
    return start, end, pointers, headers


def command_data(game, data):
    start, end, pointers, headers = directory(data)
    # The first call reads the type. The type-one branch reads the channel
    # through the same DM accessor. Do not infer the length of the script.
    first, reader = {'mk2':(0x47,0x34b), 'mk3':(0x4e,0x34e)}[game]
    for pc in (first,first+4):
        pos = 0x1000+4*pc
        op = int.from_bytes(data[pos:pos+3],'big')
        if not 0x1c <= op >> 16 <= 0x1f or (op >> 4) & 0x3fff != reader or op & 15 != 15:
            raise ValueError('DCS header reader changed')
    intervals = [(0x4040,0x4043),(0x4046,0x4048),(start,end)]
    intervals.extend((p,p+(2 if data[p] == 1 else 1)) for p in sorted(headers))
    return intervals, dict(directory_start=start, directory_end=end, slots=len(pointers),
                           distinct_headers=len(headers), empty_slots=sum(p>>16 == 255 for p in pointers.values()))


def check_reads(data, reads):
    """Check complete pointer reads and their resolved headers separately."""
    start, end, pointers, headers = directory(data)
    slots = {p for p in pointers if {p,p+1,p+2} <= reads}
    reached = {pointers[p] for p in slots} & headers
    return dict(base_read={0x4040,0x4041,0x4042} <= reads, limit_read={0x4046,0x4047} <= reads,
                complete_slots=len(slots), resolved_headers=len(reached),
                observed_types=len(reached & reads),
                observed_channels=sum(data[p] == 1 and p+1 in reads for p in reached & reads))


def scripts(data, headers, channels):
    """Walk complete records. Directory adjacency is a check, never a length."""
    sizes = {0:0,1:5,2:1,3:2,4:1,5:1,7:2,8:2,9:2,10:4,11:4,12:4,14:1,15:0}
    starts = sorted(headers)
    streams = set()
    for start,limit in zip(starts,starts[1:]+[len(data)]):
        if start+2 > limit or data[start+1] >= channels:
            raise ValueError('Invalid DCS command channel')
        at = start+2
        if data[start]==2:
            at += 2
        elif data[start]==1:
            while True:
                # Infinite waits occur on terminal records. No execution is inferred.
                if at+3 > limit or (data[at:at+2]==b'\xff\xff' and data[at+2]!=0):
                    raise ValueError('Unbounded DCS command')
                op = data[at+2]
                at += 3
                if op not in sizes or at+sizes[op] > limit:
                    raise ValueError('Unknown or truncated DCS command')
                if op==0:
                    break
                if op==1:
                    if data[at] >= channels:
                        raise ValueError('Invalid DCS stream channel')
                    streams.add(int.from_bytes(data[at+1:at+4],'big'))
                at += sizes[op]
        else:
            raise ValueError('Invalid DCS command type')
        if at > limit or (limit!=len(data) and at!=limit):
            raise ValueError('DCS command boundary differs from next entry')
    if not streams or not at <= min(streams) <= at+1:
        raise ValueError('DCS script end does not meet first stream')
    return at,sorted(streams)


def format_tables(u2):
    offsets = struct.unpack_from('>10H',u2,0x3000)
    widths = u2[0xb95:0xbb1:4]
    if widths != bytes((0,2,3,5,7,8,9)) or u2[0xb55:0xb95:4] != bytes([7,8]+[16]*13+[32]):
        raise ValueError('DCS band layout differs')
    lengths = [61,*(1<<n for n in widths[1:]),16,16,16]
    spans = [(0x3000,0x3014)]
    for offset,count in zip(offsets,lengths,strict=True):
        a = 0x3000+offset
        b = a+2*count
        if a%2 or a < 0x3020 or b>0x4000 or any(x<b and a<y for x,y in spans):
            raise ValueError('Invalid DCS codebook bounds')
        spans.append((a,b))
    return spans


def frame_ends(packet):
    """Read only in memory. The compiler cache sees the tool source alone."""
    with q.scratch_tree() as (scratch,cleanup):
        exe = scratch/('dcs-extents'+q.EXE)
        env = {'PATH':str(q.DEFAULT_CC.parent)+os.pathsep+os.environ['PATH']}
        build = cpp_build.build(q.DEFAULT_CC,['-std=c++17','-O2','-Wall','-Wextra','-Werror'],
                                [Path(__file__).with_name('dcs_extents.cpp')],q.for_system(['-static']),
                                exe,scratch,env=env,timeout=25)
        if not build['passed']:
            raise RuntimeError('DCS extent tool build failed: '+str(build.get('stderr',build))[-450:])
        result = subprocess.run([exe],input=packet,capture_output=True,timeout=10,
                                creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    if cleanup['exists_after'] or result.returncode or result.stderr:
        raise ValueError('DCS extent scan failed: '+result.stderr.decode()[-200:])
    return list(map(int,result.stdout.splitlines()))


def stream_data(game, folder, chips, u2, summary):
    sockets = sorted((r for r in chips if r['region']=='dcs'),key=lambda r:r['offset_bytes'])
    images = [(folder/s['path']).read_bytes() for s in sockets]
    size,channels = {'mk2':(0x80000,4),'mk3':(0x100000,6)}[game]
    for n,(chip,image) in enumerate(zip(sockets,images)):
        if (chip['offset_bytes']!=n*0x200000 or chip['stride_bytes']!=2 or len(image)!=size
                or hashlib.sha256(image).hexdigest()!=chip['sha256']):
            raise ValueError('DCS socket identity or mapping differs')
    if images[0]!=u2:
        raise ValueError('DCS U2 image changed')
    headers = directory(u2)[3]
    end,starts = scripts(u2,headers,channels)
    spans = defaultdict(list)
    spans[sockets[0]['path']] = [(min(headers),end),*format_tables(u2)]
    packet = bytearray(u2[:0x4000])
    records = []
    for addr,limit in zip(starts,starts[1:]+[len(images)<<20]):
        bank,first = divmod(addr,1<<20)
        after = min(size,limit-(bank<<20))
        if bank>=len(images) or first%2 or first+18>after or (not bank and first<end):
            raise ValueError('Invalid DCS stream address or alias')
        image = images[bank]
        count = int.from_bytes(image[first:first+2],'big')
        if not count:
            raise ValueError('Empty DCS stream')
        packet.extend((after-first).to_bytes(4,'big'))
        packet.extend(image[first:after])
        records.append((addr,bank,first,after,count))
    bits = frame_ends(packet)
    index = {}
    cursor = total = 0
    for addr,bank,first,after,count in records:
        values = bits[cursor:cursor+count]
        if len(values)!=count or values[0]<=144 or any(a>=b for a,b in zip(values,values[1:])):
            raise ValueError('Incomplete or unordered DCS frame ends')
        length = (values[-1]+7)//8
        if first+length>after:
            raise ValueError('DCS frame crosses the next stream')
        spans[sockets[bank]['path']].append((first,first+length))
        index[addr] = values
        cursor += count
        total += length
    if cursor!=len(bits):
        raise ValueError('Trailing DCS frame ends')
    summary.update(script_bytes=end-min(headers), streams=len(index), frames=cursor,
                   stream_bytes=total,script_end=end)
    return spans,index


def check_frames(index, frames):
    """Check contiguous payload reads against two adjacent modelled bit positions.

    The DSP prefetches two 16-bit words. Prefetch is not data-length evidence.
    Zero-refill frames carry no address evidence beyond the header.
    """
    windows = {}
    checked = empty = partial = 0
    for i,(address,first,after) in enumerate(frames):
        if address not in index:
            raise ValueError('DCS playback header absent from script references')
        if address not in windows:
            bounds = [address+22,*(address+4+2*(n//16) for n in index[address])]
            windows[address] = set(zip(bounds,bounds[1:]))
        if first==after==-1:
            empty += 1
        elif first>=after:
            raise ValueError('Invalid DCS payload range')
        elif (first,after) in windows[address]:
            checked += 1
        elif i==len(frames)-1 and any(first==a and after<b for a,b in windows[address]):
            partial += 1
        else:
            raise ValueError(f'DCS payload differs from frame boundaries at {address:x}, record {i}')
    return dict(stream_headers=len(windows), payload_ranges_equal=checked, header_only=empty,
                partial_at_stop=partial)
