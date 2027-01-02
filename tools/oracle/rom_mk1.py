"""Physical table and sample evidence from the authenticated TMS and U3 images."""
from hashlib import sha256
import re
from struct import iter_unpack

from tools.mk1 import generate_audio, m6809, roms
from tools.oracle.rom_mk1_pictures import animation_tables, animations, data_intervals, picture_tables
from tools.oracle.rom_mk1_layers import layer_tables, layers


def packed_end(rom, start, limit):
    """Bit extent only, without rendering pixels. Offsets relative to the image."""
    pos = start

    def take(width):
        nonlocal pos
        if pos + width > limit:
            raise ValueError('Truncated packed record')
        byte, shift = divmod(pos, 8)
        pos += width
        return (int.from_bytes(rom[byte:byte+3], 'little') >> shift) & ((1 << width)-1)

    # FFDE9910 and FFDE9AF0 read four words, then count+1 word arrays.
    if start % 16 or not 0 <= start < limit <= len(rom)*8:
        raise ValueError('Invalid packed record bounds')
    width, height, frames, last = (take(16) for _ in range(4))
    if not width or not height or not frames or last != 3:
        raise ValueError('Invalid packed record header')
    for _ in range(last+1):
        length = take(16)
        if not 1 <= length <= 64:
            raise ValueError('Invalid packed subrecord')
        pos += length*16

    # FFC77400 expands run lengths. FFC784F0 compares the first bit
    # read with the high bit of the reverse canonical prefix.
    def prefixes():
        lengths = []
        for _ in range(take(8)+1):
            pair = take(8)
            lengths.extend([1+(pair & 15)] * (1+(pair >> 4)))
        if len(lengths) != 64:
            raise ValueError('Invalid packed alphabet size')
        table = {}
        code = 0
        for symbol in reversed(sorted(range(64), key=lengths.__getitem__)):
            size = lengths[symbol]
            step = 1 << (16-size)
            if code % step:
                raise ValueError('Misaligned packed prefix')
            table[size, code // step] = symbol
            code += step
        if code != 65536:
            raise ValueError('Incomplete or oversubscribed packed alphabet')
        return table

    def symbol(table):
        code = 0
        for size in range(1, 17):
            code = 2*code + take(1)
            if (size, code) in table:
                return table[size, code]
        raise ValueError('Invalid packed prefix')

    lengths, distances = prefixes(), prefixes()
    # FFC788B0 counts output across frame boundaries. The distance
    # selects a slot in the initialized circular buffer, even on frame 1.
    remaining = width*height*frames
    while remaining > 0:
        if take(1):
            take(8)
            remaining -= 1
        else:
            take(6)
            symbol(distances)
            length = symbol(lengths)
            remaining -= 2 + length + (take(8) if length == 63 else 0)
    if remaining:
        raise ValueError('Packed token exceeds output dimensions')
    return pos


def packed_records(rom, rows, sites, reads):
    """Use the pinned readers' operands, never search for a byte signature."""
    def pointer(pc, pattern):
        match = re.fullmatch(pattern, rows[pc][3])
        if pc not in sites or not match:
            raise ValueError('Packed record reference changed')
        return int(match[1], 16)

    # FFDD7440 selects pairs. FFDEAB50 selects individual pointers.
    pairs = pointer(0xffdd7440, r'ADDI\s+([0-9A-F]{8})h,A1')
    single = pointer(0xffdeab50, r'ADDI\s+([0-9A-F]{8})h,A8')
    bases = {pointer(pc, r'MOVI\s+([0-9A-F]{8})h,A8') for pc in (0xffde9280, 0xffde92e0)}
    intervals = []
    for first, stop in ((pairs, 0xffde9280), (single, 0xffdead50)):
        if (not roms.BASE <= first < stop or (stop-first)%32 or stop not in sites
                or any(p in sites for p in range(first, stop, 16))):
            raise ValueError('Invalid packed directory bounds')
        lo, hi = (first-roms.BASE)//8, (stop-roms.BASE)//8
        intervals.append((lo, hi))
        bases.update(p for p, in iter_unpack('<I', rom[lo:hi]) if p)
    if len(bases) != 23 or min(bases) != roms.BASE:
        raise ValueError('Packed directory changed')
    records = []
    starts = sorted(bases)
    for base, limit in zip(starts, starts[1:]+[min(sites)]):
        end = roms.BASE + packed_end(rom, base-roms.BASE, limit-roms.BASE)
        intervals.append(((base-roms.BASE)//8, (end-roms.BASE+7)//8))
        records.append(dict(start_bits=f'{base:08x}', end_bits_exclusive=f'{end:08x}',
                            observed_words=sum(base <= a < end for a in reads)))
    return intervals, records


def stack_returns(rows, sites):
    """Check static A12 return producers. A push alone cannot prove a runtime pairing."""
    previous = {p+rows[p][0]:p for p in sites}
    def asm(p):
        return ' '.join(rows[p][3].split())

    pushed, exits = [], []
    for pc in sorted(sites):
        if asm(pc) == 'EXGPC A7':
            if asm(previous[pc]) != 'MMFM A12,A7':
                raise ValueError('Unrecognized A7 exchange')
            exits.append(pc)
        if asm(pc) != 'MOVE A7,-*A12,1':
            continue
        source = previous[pc]
        fixed = re.fullmatch(r'MOVI ([0-9A-F]{8})h,A7', asm(source))
        if fixed:
            target = int(fixed[1], 16)
        else:
            offset = re.fullmatch(r'ADDI ([0-9A-F]+)h,A7', asm(source))
            if not offset or asm(previous[source]) != 'GETPC A7':
                raise ValueError('Unrecognized A7 return producer')
            target = source + int(offset[1], 16)
            jump = pc + rows[pc][0]
            if (jump not in sites or not asm(jump).startswith(('JA ', 'JUMP '))
                    or target != jump + rows[jump][0]):
                raise ValueError('A7 does not resume after the transfer')
        pushed.append(target)
    return dict(push_sites=len(pushed), distinct_targets=len(set(pushed)), pop_sites=len(exits),
                targets_without_body=[f'{p:08x}' for p in sorted(set(pushed)-sites.keys())],
                pop_without_linear_successor=[f'{p:08x}' for p in exits if p+rows[p][0] not in sites])


def indexed_tables(rom, rows, sites, reads):
    """Static evidence on the pinned program only. No reachability assumption."""
    # Both readers use the same index at 010519C0 and a 16-bit stride.
    # FFD846A0 forwards A0 to FFD8A900. The unsigned clamp before FFCB4DA0
    # and the comparison at FFD895C0 give the same upper slot.
    def operand(pc):
        return rows[pc][3].split()[1].split(',')[0]

    upper = int(operand(0xffd895c0)[:-1],16)
    step = 1 << int(operand(0xffd89600)[:-1],16)
    if (step != 16 or upper != 9 or operand(0xffcb4d60) != operand(0xffd895c0)
            or operand(0xffd89590) != operand(0xffd8a900)
            or operand(0xffd8a930) != operand(0xffd89600)
            or operand(0xffd846b0) != 'FFD8A900h'):
        raise ValueError('TMS indexed table consumer changed')
    bases, jumps, short = set(), set(), set()
    occupied = set()
    for pc in sites:
        width, _, _, asm = rows[pc]
        occupied.update(range(pc,pc+width,16))
        match = re.fullmatch(r'MOVI\s+([0-9A-F]{8})h,A0',asm)
        if not match or pc+width not in sites:
            continue
        base = int(match[1],16)
        if base < roms.BASE or base % step:
            continue
        length, _, _, call = rows[pc+width]
        if re.fullmatch(r'(?:CALL[AR]|JA|JR)\s+(?:FFD89590|FFD846A0|FFD8A900)h',call):
            bases.add(base)
        elif re.fullmatch(r'CALL[AR]\s+FFCE4940h',call):
            short.add(base)
        elif (re.fullmatch(r'CALL[AR]\s+FFCE49B0h',call) and pc+width+length in sites
              and re.fullmatch(r'JUMP\s+A0',rows[pc+width+length][3])):
            jumps.add(base)
    # Require a second boundary at the exact extent, with no intervening
    # instructions, operands or other table bases. Keep larger gaps open.
    size = step*(upper+1)
    boundaries = bases | jumps | short
    bounded = sorted(b for b in bases if b+size in sites or b+size in boundaries)
    bounded = [b for b in bounded if not any(a in occupied or (a != b and a in boundaries)
               for a in range(b,b+size,step))]
    intervals = [((b-roms.BASE)//8,(b+size-roms.BASE)//8) for b in bounded]
    # FFCE49B0 indexes longs. Only accept a contiguous sequence of
    # generated destinations ending exactly at an independent boundary.
    dispatch = {}
    jump_reads = 0
    for b in sorted(jumps):
        end = b
        while end not in occupied and (end == b or end not in boundaries):
            i = (end-roms.BASE)//8
            if end+16 in occupied or end+16 in boundaries or int.from_bytes(rom[i:i+4],'little') not in sites:
                break
            end += 32
        if end > b and (end in sites or end in boundaries):
            intervals.append(((b-roms.BASE)//8,(end-roms.BASE)//8))
            dispatch[f'{b:08x}'] = (end-b)//32
            jump_reads += sum(a in reads for a in range(b,end,16))
    return intervals, dict(bases_bits=[f'{b:08x}' for b in bounded], words=upper+1,
                           jump_table_sizes=dispatch, jump_observed_words=jump_reads,
                           unresolved_jump_bases_bits=[f'{b:08x}' for b in sorted(jumps) if f'{b:08x}' not in dispatch],
                           unresolved_bases_bits=[f'{b:08x}' for b in sorted(bases-set(bounded))],
                           observed_words=sum(a in reads for b in bounded for a in range(b,b+size,step)))


def inline_records(rom, rows, sites):
    # FFDFBF20 pops the return address into A0 and reads two longs and
    # one word. The first long points to the word read at FFDFBF70.
    records = []
    for pc in sorted(sites):
        width, _, _, asm = rows[pc]
        if not re.fullmatch(r'CALL[AR]\s+FFDFBF20h',asm):
            continue
        first = pc+width
        offset = (first-roms.BASE)//8
        source = int.from_bytes(rom[offset:offset+4],'little')
        if source != first+80 or offset+12 > len(rom) or any(a in sites for a in range(first,source+16,16)):
            raise ValueError('Inline TMS record changed')
        records.append((offset,offset+12))
    return records


def sample_spans(data, start, end, adjustment):
    """E4F0..E501 selects a record. DD2A increments Y before DD32 compares it."""
    if not 0 <= start < end <= len(data) or (end-start)%5 or end-start > 128:
        raise ValueError('Invalid U3 descriptor table')
    ranges = []
    for selector, first, limit in iter_unpack('>BHH',data[start:end]):
        after = limit-adjustment
        if selector & 0x80 or not 0x4000 <= first < after <= 0xc000:
            raise ValueError('Invalid U3 sample window')
        base = m6809.u3_offset(selector & 7,first,len(data))
        ranges.append((base,base+after-first))
    return ranges


def script_records(data, physical, roots, handlers):
    """Follow DEC2 data records. Keys are handler PCs, widths include the selector."""
    widths = {
        0xe4b4:4, 0xe482:3, 0xedec:3, 0xec50:2, 0xe8c5:2, 0xe9e5:3,
        0xea6a:3, 0xea66:3, 0xe78c:3, 0xe5ea:2, 0xe5a2:3, 0xe518:2,
        0xe5ce:3, 0xf086:3, 0xf0a8:3, 0xf0d0:3, 0xf0f0:3, 0xf183:3,
        0xf1aa:1, 0xf1c4:1, 0xde5c:2, 0xede6:2, 0xe283:2, 0xe2b4:2,
    }
    pending = [(pc,(),()) for pc in roots]
    seen, records, operands = set(), {}, set()
    while pending:
        state = pending.pop()
        if state in seen:
            continue
        seen.add(state)
        pc, returns, loops = state
        at = physical(pc)
        tag = data[at]
        index = tag & 63
        if index >= len(handlers):
            raise ValueError('U3 script enters an unproved dispatch slot')
        target = handlers[index]
        size = widths.get(target)
        dest = None
        terminal = target in (0xe62e,0xe721,0xe44e)
        if terminal:
            size = 1
        elif target in (0xeede,0xee32,0xe1a5):
            # EF78/EEC4: bit 7 of the first operand selects a short duration.
            size = 3 if data[physical(pc+1)] & 128 else 4
        elif target in (0xe75c,0xf357):
            size = 3
            dest = data[physical(pc+1)]*256 + data[physical(pc+2)]
            if target == 0xe75c:
                returns += (pc+size,)
                if len(returns) >= 8:
                    raise ValueError('U3 script return stack overflow')
        elif target == 0xe425:
            size = 1
            if returns:
                dest, returns = returns[-1], returns[:-1]
        elif target == 0xe36d:
            # E39A saves the following address. A zero repeat count never exits.
            size = 2
            loops += (data[physical(pc+1)],)
            if len(loops) > 3:
                raise ValueError('Recheck U3 loop nesting')
        elif target == 0xe6de:
            if not loops:
                raise ValueError('U3 script loop without opener')
            size, terminal = 1, not loops[-1]
            loops = loops[:-1]
        elif target == 0xeb01 or (target == 0xe3ac and tag & 64):
            # FD54 copies the caller's return stack to the new channel.
            size = 6
        elif target == 0xf265 and tag & 64:
            size = 11  # F346 consumes the next selector at operand offset A.
        if size is None:
            raise ValueError(f'Unknown U3 script layout at {pc:04x}')
        if physical(pc+size-1) != at+size-1:
            raise ValueError('U3 script record crosses a bank')
        records[pc] = size
        operands.update(range(pc+1,pc+size))
        if not terminal:
            pending.append((pc+size if dest is None else dest,returns,loops))
    if operands.intersection(records):
        raise ValueError('U3 script target inside operand')
    return records


def effect_end(data, start, limit, sentinel):
    # E7BB/E7BD read pairs, but E7C3 tests only the first byte of the terminator.
    for pos in range(start,limit,2):
        if data[pos] == sentinel:
            return pos+1
    raise ValueError('Unterminated U3 effect')


def voice_tables(data, start, end, aliases, stop):
    """Both directories use big-endian pointers into the same three-byte records."""
    if not 0 <= start < end <= aliases < stop <= len(data) or stop-aliases > 128:
        raise ValueError('Invalid U3 voice directory bounds')
    first = int.from_bytes(data[start:start+2], 'big')
    if not start < first < end or (first-start)%2 or (stop-aliases)%2 or (end-first)%3:
        raise ValueError('Invalid U3 voice record boundary')
    records = range(first,end,3)
    pointers = sorted(p for p, in iter_unpack('>H',data[start:first]))
    if pointers != list(records) or any(p not in records for p, in iter_unpack('>H',data[aliases:stop])):
        raise ValueError('Invalid U3 voice pointer')
    return len(records)


def evidence(data, nodes):
    if sha256(data).hexdigest() != generate_audio.U3_SHA256:
        raise ValueError('U3 identity differs')
    if any(b or p < 0xc000 for b,p in nodes):
        raise ValueError('Recheck banked 6809 control flow')
    code = {pc:ins for (_,pc),ins in nodes.items()}
    targets, indirect = set(), set()
    for pc, ins in code.items():
        op = ins.mnemonic
        if op in ('JMP','JSR'):
            if ins.mode == m6809.EXT:
                targets.add(ins.value)
            else:
                indirect.add(pc)
        if ins.mode in (m6809.REL8,m6809.REL16) and op not in ('BRN','LBRN'):
            targets.add(ins.value)
        if op not in ('RTS','RTI','JMP','BRA','LBRA') and not (op.startswith('PUL') and ins.value & 128):
            targets.add(ins.next)
    if targets-code.keys() or indirect != {0xdec2,0xf5bd}:
        raise ValueError('Unresolved U3 control flow, recheck audio nodes')

    # DD68 and DD3B select the same bank on startup and after every sample.
    bank = code[0xdd68].value & 7
    if bank != code[0xdd3b].value & 7:
        raise ValueError('Inconsistent U3 table bank')
    spans = []

    def physical(address):
        if not 0x4000 <= address <= 0xffff:
            raise ValueError('U3 pointer outside ROM')
        return m6809.u3_offset(bank,address,len(data))

    def word(address):
        at = physical(address)
        if physical(address+1) != at+1:
            raise ValueError('U3 word crosses a bank')
        spans.append((at,at+2))
        return int.from_bytes(data[at:at+2],'big')

    # The self-test reads a terminated bank list and accumulates each 32 KiB
    # window. A checksum does not classify the contents of the window.
    base = physical(code[0xdde8].value)
    selectors = data[base:base+8]
    if (sorted(n & 7 for n in selectors) != list(range(8)) or data[base+8] != code[0xdded].value
            or any((-sum(data[(n&7)*32768:((n&7)+1)*32768])) & 255 != n for n in selectors)):
        raise ValueError('Sound ROM bank self-test differs')
    spans.append((base,base+9))
    records = physical(word(code[0xe4f0].value))
    after = physical(word(code[0xec86].value))
    samples = sample_spans(data,records,after,code[0xe4f7].value)
    spans.append((records,after))

    # DEDB and FA5E load pointers. Both consumers advance X by two bytes
    # after a word load, then read one byte. The next independent table
    # and first instruction bound the records and the second directory.
    start, end, aliases = (code[p].value for p in (0xded4,0xf062,0xfa5a))
    stop = min(pc for pc in code if pc >= aliases)
    if start != code[0xeb14].value or start < 0xc000:
        raise ValueError('U3 voice directory changed')
    fixed = physical(0xc000)-0xc000
    voices = voice_tables(memoryview(data)[fixed:],start,end,aliases,stop)
    spans.extend(((physical(start),physical(end)),(physical(aliases),physical(stop))))

    # Independently indexed byte tables. F06B uses A and E473 uses D.
    # EA0F and E1BA use masked A. These are structural extents, not reads.
    rising, falling, flags, bits = (code[p].value for p in (0xf062,0xe470,0xea0c,0xe1b0))
    if not (rising < falling < flags < bits and falling-rising == code[0xf065].value+1
            and flags+code[0xea0a].value+1 == bits and code[0xe1b5].value == 7):
        raise ValueError('U3 lookup extents changed')
    up, down = data[physical(rising):physical(falling)], data[physical(falling):physical(flags)]
    if (any(a >= b for a,b in zip(up,up[1:])) or any(a < b for a,b in zip(down,down[1:]))
            or any(data[physical(bits+i)] != 1 << i for i in range(8))
            or any(pc in code for pc in range(start,bits+8))):
        raise ValueError('U3 lookup structure changed')
    spans.append((physical(rising),physical(bits+8)))

    # F57F and F9FC are inclusive unsigned bounds. Both tables share F5A6
    # and dispatch via F5BD. Follow only indices present in those records.
    commands = []
    handlers = set()
    for compare, load in ((0xf57f,0xf5a3),(0xf9fc,0xfa26)):
        bound = physical(code[compare].value)
        spans.append((bound,bound+1))
        start = physical(word(code[load].value))
        end = start+2*(data[bound]+1)
        if not bank*32768 <= start < end <= (bank+1)*32768:
            raise ValueError('U3 command table exceeds bank')
        spans.append((start,end))
        commands.extend(iter_unpack('BB',data[start:end]))
    scripts, patches = set(), set()
    for slot, arg in set(commands):
        target = word(code[0xf5b6].value+2*slot)
        if target not in code:
            raise ValueError(f'Missing U3 command target {target:04x}')
        handlers.add(target)
        if target == 0xf3d3:
            # F410 uses a signed A offset. F413..F451 walk ten channel words.
            if arg >= 64:
                raise ValueError('Recheck signed U3 channel index')
            row = word(word(code[0xf40d].value)+2*arg)
            for channel in range(code[0xf413].value):
                scripts.add(word(row+2*channel))
        elif target in (0xf69b,0xf949,0xf629):
            row = word(word(code[target].value)+2*arg)
            at = physical(row)
            spans.append((at,at+1))
            if target == 0xf949:
                # F991..F99D passes the tail to entry zero, E7BB/E7BD.
                if word(code[0xdebf].value) != 0xe7b9:
                    raise ValueError('U3 command consumer changed')
                end = effect_end(data,at+1,physical(0xbfff)+1,code[0xe7c3].value)
                spans.append((at+1,end))
                for selector in data[at+1:end-1:2]:
                    patches.add(word(word(code[0xe7e8].value)+2*selector))
            else:
                # F64F..F680 and F724..F732 index one pointer per set
                # channel bit.
                channels = data[at].bit_count()
                for i in range(channels):
                    scripts.add(word(row+1+i*2))
                if target == 0xf69b:
                    # F774..F783 advance past all channel pointers. F7A8
                    # consumes one additional pointer for a nonzero mask.
                    tail = row+1+2*channels
                    flag = physical(tail)
                    spans.append((flag,flag+1))
                    if data[flag]:
                        scripts.add(word(tail+1))

    # DEC2 has a 6-bit index, but the last two slots overlap instructions.
    # Stop before the first instruction and retain both as unresolved.
    table = code[0xdebf].value
    slots = code[0xdebc].value+1
    entries = []
    for i in range(slots):
        address = table+2*i
        if address in code or address+1 in code:
            break
        target = word(address)
        if target not in code:
            raise ValueError(f'Missing U3 script target {target:04x}')
        entries.append(target)
    if slots != 64:
        raise ValueError('Recheck U3 dispatch mask')
    record_start = len(spans)
    records_by_pc = script_records(data,physical,scripts,entries)
    instruments = set()
    for pc,size in records_by_pc.items():
        at = physical(pc)
        spans.append((at,at+size))
        if entries[data[at] & 63] == 0xec50:
            instruments.add(word(code[0xec86].value)+data[at+1]*code[0xec89].value)
    # E7F3..E853 and EC86..ED5E index fixed-size records, not the gaps between them.
    for group,width in ((patches,5),(instruments,code[0xec89].value)):
        for pc in group:
            if physical(pc+width-1) != physical(pc)+width-1:
                raise ValueError('U3 record crosses a bank')
            spans.append((physical(pc),physical(pc)+width))
    limit = physical(min(code))
    if any(b > limit for a,b in spans[record_start:]):
        raise ValueError('Unexpected U3 data overlap')
    return spans, samples, dict(descriptor_offset=records, direct_destinations=len(targets), command_records=len(commands),
                                voice_records=voices, voice_aliases=(stop-aliases)//2,
                                command_targets=len(handlers), script_targets=len(set(entries)),
                                script_starts=len(scripts), script_records=len(records_by_pc),
                                script_bytes=sum(records_by_pc.values()), patch_records=len(patches),
                                instrument_records=len(instruments), unproved_script_indices=list(range(len(entries),slots)),
                                sample_records=len(samples))


def check_runs(runs, first_record, samples):
    """A legal stop or a later command can interrupt a clip at any byte."""
    seen = set()
    total = repeats = completed = 0
    for record, first, count, repeated in runs:
        index, remainder = divmod(record-first_record,5)
        if remainder or not 0 <= index < len(samples):
            raise ValueError('Unknown U3 sample descriptor')
        start, after = samples[index]
        if (not 0 <= repeated <= max(0,count-1) or not 0 <= count-repeated <= after-start
                or first != (start if count else -1)):
            raise ValueError('Original sample read outside U3 descriptor')
        if count:
            seen.add(index)
            total += count
            repeats += repeated
            completed += count-repeated == after-start
    return dict(descriptors_read=len(runs), distinct_played=len(seen), bus_reads=total,
                repeated_reads=repeats, complete_runs=completed)
