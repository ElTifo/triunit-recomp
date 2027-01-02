"""MK1 picture descriptors, animation records and shared TMS table readers."""
import re
from struct import unpack_from

from tools.mk1 import roms


def picture_tables(rom, rows, sites, reads, video_bits):
    """Structural evidence only. Program references and graphics offsets are in bits."""
    # FFC805E0 and FFC80D10 read dimensions, signed offsets and the
    # graphics address. FFC805E0 sets six bits per pixel.
    occupied = {p for pc in sites for p in range(pc,pc+rows[pc][0],16)}
    candidates = {}
    pointers = {unpack_from('<I',rom,i)[0] for i in range(0,len(rom)-3,2)
                if rom[i+3] == 0xff and rom[i+2] >= 0x80 and not rom[i] & 15}
    for i in range(0,len(rom)-11,2):
        w,h,x,y,address = unpack_from('<HHhhI',rom,i)
        if (not 0 < w <= 512 or not 0 < h <= 512 or not -512 <= x < 512
                or not -512 <= y < 512 or address % 2):
            continue
        end = address + 6*w*h
        if 0x02000000 <= address and end <= 0x02000000+video_bits:
            pc = roms.BASE+i*8
            if occupied.isdisjoint(range(pc,pc+96,16)):
                candidates[pc] = address,end

    # Require an exact shared edge in graphics and either a ROM pointer
    # or the same ordering in program memory. No inference from gaps.
    starts = {a for a,_ in candidates.values()}
    ends = {b for _,b in candidates.values()}
    records = {p for p,(a,b) in candidates.items() if p in pointers and (a in ends or b in starts)}
    for p,(_,end) in candidates.items():
        for next_pc in (p+96,p+128):
            if next_pc in candidates and candidates[next_pc][0] == end:
                records.update((p,next_pc))
    spans = [(p,p+96) for p in sorted(records)]
    # FFDB4B30 loads the optional pointer at +60h, FFCE1930 queues
    # the following count of words. Require a second exact boundary.
    palettes = set()
    for p in sorted(records):
        if p+128 not in records:
            continue
        target, = unpack_from('<I',rom,(p+96-roms.BASE)//8)
        offset = (target-roms.BASE)//8
        if (0 <= offset <= len(rom)-2 and not target%16
                and 0 < unpack_from('<H',rom,offset)[0] <= 64):
            palettes.add(target)
            spans.append((p+96,p+128))
    unresolved = []
    for p in sorted(palettes):
        count, = unpack_from('<H',rom,(p-roms.BASE)//8)
        end = p+16*(count+1)
        if 0 < count <= 64 and (end in palettes or end in records or end in sites):
            spans.append((p,end))
        else:
            unresolved.append(f'{p:08x}')
    spans.sort()
    if (any(a < b for (_,b),(a,_) in zip(spans,spans[1:]))
            or any(not occupied.isdisjoint(range(a,b,16)) for a,b in spans)):
        raise ValueError('Overlapping picture evidence')
    intervals = [((a-roms.BASE)//8,(b-roms.BASE)//8) for a,b in spans]
    return intervals, dict(descriptors=len(records), with_pointer_value=len(records & pointers),
                           palette_targets=len(palettes), palette_records=len(palettes)-len(unresolved),
                           unresolved_palette_targets=unresolved,
                           observed_words=sum(p in reads for a,b in spans for p in range(a,b,16))), records


def table_reader(rom):
    def value(p):
        i = (p-roms.BASE)//8
        if p%16 or not 0 <= i <= len(rom)-4:
            raise ValueError('Invalid table pointer')
        return unpack_from('<I',rom,i)[0]
    return value


def table_base(rows, sites, pc, instruction, register):
    match = re.fullmatch(rf'{instruction}\s+([0-9A-F]{{8}})h,{register}',rows[pc][3])
    if pc not in sites or not match:
        raise ValueError('Table reader changed')
    return int(match[1],16)


def data_intervals(spans, rows, sites):
    occupied = {p for pc in sites for p in range(pc,pc+rows[pc][0],16)}
    if any(not occupied.isdisjoint(range(a,b,16)) for a,b in spans):
        raise ValueError('Table overlaps code')
    return [((a-roms.BASE)//8,(b-roms.BASE)//8) for a,b in spans]


def animation_tables(rom, sites, pictures, reads, directory, handlers, roots, frames):
    """Follow the two levels of long pointers and the variable-width records in bit space."""
    value = table_reader(rom)

    spans = set()
    def longs(a,b):
        if a >= b or (b-a)%32:
            raise ValueError('Invalid animation directory')
        spans.add((a,b))
        return [value(p) for p in range(a,b,32)]

    if longs(*handlers) != [0xffc86740,0xffc86760,0xffc86790,0xffc867e0,0xffc86830,0xffc86710]:
        raise ValueError('Animation command handlers changed')
    bases = set(longs(*directory))
    pending = set(roots)
    for base in bases:
        # Stop exactly at the earliest referenced list. Zero slots share
        # the stride and take the explicit null branch at FFCE4B40.
        p, end = base, value(base)
        while p < end:
            target = value(p)
            if target:
                pending.add(target)
                end = min(end,target)
            p += 32
        if end != p or p == base:
            raise ValueError('Invalid animation table boundary')
        spans.add((base,end))

    # FFC86550 consumes longs. Commands 3 and 4 take one and two
    # additional words. Command 1 replaces A9, command 6 calls through A0.
    starts = len(pending)
    seen, callbacks = set(), set()
    frames = set(frames)
    while pending:
        p = pending.pop()
        while p not in seen:
            seen.add(p)
            op = value(p)
            size = (32,64,32,48,64,64,64)[op] if op <= 6 else 32
            if size > 32:
                value(p+size-32)
            spans.add((p,p+size))
            if op == 1:
                pending.add(value(p+32))
            elif op == 6:
                callbacks.add(value(p+32))
            elif op == 5:
                frames.add(value(p+32))
            elif op > 6 and op not in pictures:
                frames.add(op)
            if op in (0,1):
                break
            p += size
    if not callbacks.issubset(sites):
        raise ValueError('Untranslated animation callback')

    # FFC99D30 and FFC83220 consume lists of picture descriptors.
    # Some entries also occur directly in the directory (FFCC6390).
    for start in frames:
        p = start
        while value(p) in pictures:
            spans.add((p,p+32))
            p += 32
        if p == start or value(p):
            raise ValueError('Invalid animation frame')
        spans.add((p,p+32))
    ordered = sorted(spans)
    if any(a < b for (_,b),(a,_) in zip(ordered,ordered[1:])):
        raise ValueError('Overlapping animation records')
    return ordered, dict(directories=len(bases), roots=starts, records=len(seen), frames=len(frames),
                         callbacks_bits=[f'{a:08x}' for a in sorted(callbacks)],
                         observed_words=sum(p in reads for a,b in ordered for p in range(a,b,16)))


def animations(rom, rows, sites, pictures, reads):
    # FFCE4AA0 indexes the directory then the selected table at 32-bit strides.
    directory = table_base(rows,sites,0xffce4ad0,'ADDI','A0'), 0xffce4cb0
    handlers = table_base(rows,sites,0xffc86600,'ADDI','A1'), 0xffc86710
    if not {directory[1],handlers[1],0xffc86550,0xffc99d30,0xffc83220,0xffcc6390} <= set(sites):
        raise ValueError('Missing animation reader or boundary')
    roots = {table_base(rows,sites,pc,'MOVI','A9') for pc in (0xffd38400,0xffd384b0,0xffdaf4a0)}
    frames = {table_base(rows,sites,pc,'MOVI','A5') for pc in sites if rows[pc][3].startswith('MOVI')
              and rows[pc][3].endswith('h,A5') and pc+rows[pc][0] in sites
              and re.fullmatch(r'CALL[AR]\s+FFC831C0h',rows[pc+rows[pc][0]][3])}
    spans, info = animation_tables(rom,sites,pictures,reads,directory,handlers,roots,frames)
    return data_intervals(spans,rows,sites), info
